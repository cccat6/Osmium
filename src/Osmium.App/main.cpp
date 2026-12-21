#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <wil/resource.h>

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.Windows.AppLifecycle;
import winrt.Windows.ApplicationModel.Activation;
import winrt.Windows.Foundation;
import Osmium.App;
import Osmium.Core.Engine;
import Osmium.Core.LocalizationService;
import Osmium.Core.AppVersionInfo;
import Osmium.Core.ServiceAutoStart;
import Osmium.Core.SettingsService;
import Osmium.Core.DeploymentCli;
import Osmium.Core.ServiceBootHostSupervisor;
import Osmium.Core.ServiceHostRuntime;
import Osmium.Core.StartupService;
import Osmium.Core.StartupDiagnostics;
import Osmium.Update.Models;
import Osmium.Update.PathPolicy;
import Osmium.Update.WindowsLocation;
import Osmium.Update.Handoff;
import Osmium.Update.ReleaseIndex;
import Osmium.Update.UpdateDownloadClient;

namespace
{
    void ActivateWindowForProcess(DWORD processId)
    {
        struct Search final
        {
            DWORD ProcessId; HWND Window;
        } search{ processId, nullptr };
        EnumWindows([](HWND window, LPARAM parameter) -> BOOL
                    {
                        auto& state = *reinterpret_cast<Search*>(parameter);
                        DWORD owner{};
                        GetWindowThreadProcessId(window, &owner);
                        if (owner == state.ProcessId && IsWindowVisible(window))
                        {
                            state.Window = window;
                            return FALSE;
                        }
                        return TRUE;
                    }, reinterpret_cast<LPARAM>(&search));
        if (!search.Window) return;
        if (IsIconic(search.Window)) ShowWindow(search.Window, SW_RESTORE);
        SetForegroundWindow(search.Window);
        FLASHWINFO flash{ sizeof(flash), search.Window, FLASHW_TRAY | FLASHW_TIMERNOFG, 3, 0 };
        FlashWindowEx(&flash);
    }

    void RedirectActivation(winrt::Microsoft::Windows::AppLifecycle::AppActivationArguments const& arguments,
                            winrt::Microsoft::Windows::AppLifecycle::AppInstance const& instance)
    {
        wil::unique_event completed;
        completed.create(wil::EventOptions::ManualReset);
        HANDLE signalHandle{};
        if (!DuplicateHandle(GetCurrentProcess(), completed.get(), GetCurrentProcess(), &signalHandle,
                             0, FALSE, DUPLICATE_SAME_ACCESS)) winrt::throw_last_error();

        // The completion handler may outlive the wait if the target instance is unresponsive.
        winrt::handle signal{signalHandle};
        const winrt::Windows::Foundation::IAsyncAction operation = instance.RedirectActivationToAsync(arguments);
        operation.Completed([signal = std::move(signal)](winrt::Windows::Foundation::IAsyncAction const&,
                                                       winrt::Windows::Foundation::AsyncStatus) { SetEvent(signal.get()); });

        constexpr DWORD RedirectTimeoutMilliseconds = 15000;
        const HANDLE event = completed.get();
        DWORD index{};
        const HRESULT result = CoWaitForMultipleObjects(CWMO_DEFAULT, RedirectTimeoutMilliseconds, 1, &event, &index);
        if (FAILED(result))
        {
            try { operation.Cancel(); }
            catch (const winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
            if (result == RPC_S_CALLPENDING)
                throw winrt::hresult_error{HRESULT_FROM_WIN32(ERROR_TIMEOUT),
                    winrt::hstring{Osmium::Core::LocalizationService::GetString(L"Startup_ExistingInstanceUnresponsive")}};
            winrt::check_hresult(result);
        }
        operation.GetResults();
        ActivateWindowForProcess(instance.ProcessId());
    }

    bool IsSecondaryInstance()
    {
        using winrt::Microsoft::Windows::AppLifecycle::AppInstance;
        const auto instance = AppInstance::FindOrRegisterForKey(L"Osmium");
        if (instance.IsCurrent()) return false;
        const auto activation = AppInstance::GetCurrent().GetActivatedEventArgs();
        RedirectActivation(activation, instance);
        return true;
    }

    bool HandOffPendingRecovery(bool launchAtStartup)
    {
        const auto root = Osmium::Core::ExecutableDirectory();
        const auto journal = root / L".osmium-update" / L"journal.json";
        const auto updater = root / L"updater" / L"Osmium.Updater.exe";
        if (!std::filesystem::is_regular_file(journal) || !std::filesystem::is_regular_file(updater)) return false;

        FILETIME creation{}, exit{}, kernel{}, user{};
        if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) winrt::throw_last_error();
        ULARGE_INTEGER started{};
        started.LowPart = creation.dwLowDateTime;
        started.HighPart = creation.dwHighDateTime;
        constexpr std::uint64_t FileTimeToDotNetTicks = 504911232000000000ULL;
        const auto dotNetTicks = started.QuadPart + FileTimeToDotNetTicks;

        std::wstring command = L"\"" + updater.native() + L"\" --launch " +
            std::to_wstring(GetCurrentProcessId()) + L" " + std::to_wstring(dotNetTicks);
        if (launchAtStartup) command += L" --startup";
        std::vector<wchar_t> mutableCommand(command.begin(), command.end());
        mutableCommand.push_back(L'\0');
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(updater.c_str(), mutableCommand.data(), nullptr, nullptr, FALSE, 0, nullptr,
                            root.c_str(), &startup, &process)) winrt::throw_last_error();
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return true;
    }

    bool CheckAndHandOffSignedUpdate(bool launchAtStartup, bool& updateCurrent)
    {
        try
        {
            const auto root = Osmium::Core::ExecutableDirectory();
            const auto updater = root / L"updater" / L"Osmium.Updater.exe";
            if (!std::filesystem::is_regular_file(updater) || Osmium::Update::IsInstalling(root) ||
                !Osmium::Update::LoadEmbeddedUpdatePublicKey()) return false;
            if (!Osmium::Update::IsProtectedInstall(root) && Osmium::Update::OwnsSystemService(root)) return false;

#if defined(_M_ARM64)
            constexpr std::wstring_view architecture = L"arm64";
#else
            constexpr std::wstring_view architecture = L"x64";
#endif
            Osmium::Core::SettingsService settings(root);
            auto server = settings.ReadSettings().SignalingServerUrl();
            if (server.starts_with(L"wss://")) server.replace(0, 6, L"https://");
            else if (server.starts_with(L"ws://")) server.replace(0, 5, L"http://");
            if (!server.starts_with(L"https://")) return false;
            const auto authorityStart = server.find(L"://") + 3;
            const auto pathStart = server.find(L'/', authorityStart);
            const auto origin = server.substr(0, pathStart);

            const auto state = Osmium::Update::StateDirectory(root);
            const auto gatePath = Osmium::Update::LockPath(state);
            if (std::filesystem::exists(gatePath))
            {
                HANDLE gate = CreateFileW(gatePath.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (gate == INVALID_HANDLE_VALUE) return true;
                CloseHandle(gate);
            }

            std::optional<Osmium::Update::UpdateEnvelope> envelope;
            bool fetched = false;
            try
            {
                envelope = Osmium::Update::CheckForWindowsUpdate(origin, architecture, Osmium::Core::AppVersionInfo::Current());
                fetched = true;
            }
            catch (...)
            {
                const auto pending = Osmium::Update::ReadPendingUpdate(state);
                if (pending && CompareStringOrdinal(pending->Origin.c_str(), -1, origin.c_str(), -1, TRUE) == CSTR_EQUAL)
                    envelope = pending->Envelope;
                else return false;
            }
            if (!envelope)
            {
                std::filesystem::remove(Osmium::Update::PendingPath(state));
                updateCurrent = true;
                return false;
            }

            const auto release = Osmium::Update::VerifyEnvelope(*envelope, architecture);
            const auto installed = Osmium::Core::AppVersionInfo::ParseFourPart(Osmium::Core::AppVersionInfo::Current());
            const auto latest = Osmium::Core::AppVersionInfo::ParseFourPart(release.Version);
            if (!installed || !latest) return false;
            if (*latest <= *installed)
            {
                updateCurrent = fetched;
                return false;
            }
            Osmium::Update::SavePendingUpdate(state, { origin, *envelope });

            FILETIME creation{}, exited{}, kernel{}, user{};
            if (!GetProcessTimes(GetCurrentProcess(), &creation, &exited, &kernel, &user)) winrt::throw_last_error();
            ULARGE_INTEGER start{};
            start.LowPart = creation.dwLowDateTime;
            start.HighPart = creation.dwHighDateTime;
            constexpr std::uint64_t FileTimeToDotNetTicks = 504911232000000000ULL;
            const auto ticks = start.QuadPart + FileTimeToDotNetTicks;
            std::wstring command = L"\"" + updater.native() + L"\" --update " +
                std::to_wstring(GetCurrentProcessId()) + L" " + std::to_wstring(ticks);
            if (launchAtStartup) command += L" --startup";
            std::vector<wchar_t> mutableCommand(command.begin(), command.end());
            mutableCommand.push_back(L'\0');
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION process{};
            if (!CreateProcessW(updater.c_str(), mutableCommand.data(), nullptr, nullptr, FALSE, 0, nullptr,
                                root.c_str(), &startup, &process)) winrt::throw_last_error();
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return true;
        }
        catch (...)
        {
            OutputDebugStringW(L"Signed startup update check failed; starting the installed app.\r\n");
            return false;
        }
    }
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    HANDLE desktopUiMutex = nullptr;
    bool apartmentInitialized = false;
    bool interactive = false;
    const auto releaseDesktop = [&]() noexcept
    {
        if (!desktopUiMutex) return;
        ReleaseMutex(desktopUiMutex);
        Osmium::Core::CloseNativeHandle(desktopUiMutex);
        desktopUiMutex = nullptr;
    };
    const auto cleanup = wil::scope_exit([&]() noexcept
    {
        releaseDesktop();
        if (apartmentInitialized) winrt::uninit_apartment();
    });
    try
    {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        apartmentInitialized = true;
        bool launchAtStartup = false;
        bool updateCurrent = false;
        int argumentCount = 0;
        auto arguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
        const std::unique_ptr<wchar_t*, decltype(&LocalFree)> argumentStorage(arguments, LocalFree);
        if (arguments)
        {
            if (argumentCount > 1 && std::wstring_view(arguments[1]) == L"--deployment-cli")
                return Osmium::Core::RunDeploymentCli({arguments + 2, static_cast<std::size_t>(argumentCount - 2)});
            if (argumentCount > 1 && std::wstring_view(arguments[1]) == L"--display-recovery")
            {
                if (argumentCount != 5) return 1;
                const Osmium::Core::Engine engine;
                return engine.RunDisplayRecovery({ arguments + 2, 3 });
            }
            for (int i = 1; i < argumentCount; ++i)
                launchAtStartup |= std::wstring_view(arguments[i]) == L"--startup";
            for (int i = 1; i < argumentCount; ++i)
            {
                const auto argument = std::wstring_view(arguments[i]);
                if ((argument == L"--service" || argument == L"--service-host" || argument == L"--input-agent") &&
                    std::filesystem::is_regular_file(Osmium::Core::ExecutableDirectory() / L".osmium-update" / L"journal.json"))
                    return 2;
                if (argument == L"--service" || argument == L"--sas-once" || argument == L"--input-agent" ||
                    argument == L"--install-service" || argument == L"--uninstall-service" ||
                    argument == L"--install-drivers" || argument == L"--uninstall-drivers" ||
                    argument == L"--install-vdd" || argument == L"--uninstall-vdd")
                {
                    std::unique_ptr<Osmium::Core::ServiceBootHostSupervisor> bootSupervisor;
                    if (argument == L"--service")
                    {
                        bootSupervisor = std::make_unique<Osmium::Core::ServiceBootHostSupervisor>();
                        bootSupervisor->Start();
                    }
                    Osmium::Core::Engine engine;
                    const int result = engine.RunServiceCommand(argument);
                    return result;
                }
                if (argument == L"--enable-boot-service" || argument == L"--disable-boot-service")
                {
                    std::wstring_view ownerSid;
                    for (int arg = 1; arg + 1 < argumentCount; ++arg)
                        if (std::wstring_view(arguments[arg]) == L"--owner-sid") ownerSid = arguments[++arg];
                    const bool result = argument == L"--enable-boot-service"
                        ? Osmium::Core::EnableServiceAutoStart({}, ownerSid)
                        : Osmium::Core::DisableServiceAutoStart();
                    return result ? 0 : 1;
                }
                if (argument == L"--service-host")
                {
                    std::filesystem::path dataDirectory;
                    for (int arg = 1; arg + 1 < argumentCount; ++arg)
                        if (std::wstring_view(arguments[arg]) == L"--data-dir")
                            dataDirectory = arguments[++arg];
                    if (dataDirectory.empty()) dataDirectory = Osmium::Core::GetServiceProfileDirectory();
                    return Osmium::Core::RunServiceHost(dataDirectory);
                }
            }
            interactive = true;
            if (HandOffPendingRecovery(launchAtStartup))
            {
                return 0;
            }
            if (Osmium::Core::IsServiceAutoStartEnabled() && Osmium::Core::IsServiceHostStreaming())
            {
                Osmium::Core::SignalServiceHostYield(!launchAtStartup);
                while (Osmium::Core::IsServiceHostStreaming()) Sleep(500);
            }
            if (IsSecondaryInstance())
            {
                return 0;
            }
            if (CheckAndHandOffSignedUpdate(launchAtStartup, updateCurrent))
            {
                return 0;
            }
            desktopUiMutex = static_cast<HANDLE>(Osmium::Core::AcquireDesktopUiActiveMutex());
            if (!desktopUiMutex)
            {
                return 0;
            }
            if (Osmium::Core::IsServiceAutoStartEnabled())
            {
                Osmium::Core::SignalServiceHostYield(!launchAtStartup);
                Sleep(600);
            }
        }
        else
        {
            interactive = true;
            if (IsSecondaryInstance()) return 0;
            if (CheckAndHandOffSignedUpdate(false, updateCurrent)) return 0;
            desktopUiMutex = static_cast<HANDLE>(Osmium::Core::AcquireDesktopUiActiveMutex());
            if (!desktopUiMutex) return 0;
            if (Osmium::Core::IsServiceAutoStartEnabled())
            {
                Osmium::Core::SignalServiceHostYield(true);
                Sleep(600);
            }
        }
        const Osmium::Core::SettingsService settings(Osmium::Core::ExecutableDirectory());
        Osmium::Core::LocalizationService::InitializeUiLanguage(settings.ReadSettings().Language);
        winrt::Microsoft::UI::Xaml::Application::Start([launchAtStartup, updateCurrent](auto&&)
                                                       {
                                                           winrt::make<winrt::Osmium::implementation::App>(launchAtStartup, updateCurrent);
                                                       });
        return 0;
    }
    catch (const winrt::hresult_error& error)
    {
        releaseDesktop();
        Osmium::Core::ReportStartupFailure(error.message(), interactive);
    }
    catch (const std::exception& error)
    {
        releaseDesktop();
        try
        {
            const winrt::hstring detail = winrt::to_hstring(error.what());
            Osmium::Core::ReportStartupFailure(detail, interactive);
        }
        catch (...) { Osmium::Core::ReportStartupFailure(L"Standard exception", interactive); }
    }
    catch (...)
    {
        releaseDesktop();
        Osmium::Core::ReportStartupFailure(L"Unknown exception", interactive);
    }
    return 1;
}
