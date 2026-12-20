module;

#include <windows.h>

module Osmium.Core.DeploymentCli;

import std;
import winrt_base;
import winrt.Windows.Data.Json;
import Osmium.Core.SettingsService;
import Osmium.Core.ServiceAutoStart;
import Osmium.Core.DeviceIdentity;
import Osmium.Core.Engine;
import Osmium.Core.LocalizationService;
import Osmium.Core.DpapiStorage;

namespace Osmium::Core
{
    namespace
    {
        using namespace winrt::Windows::Data::Json;

        struct Options final
        {
            bool install{}, rotate{}, readFixed{};
            std::optional<HostAccessMode> mode;
            std::optional<int> bitrate;
        };

        struct DesktopGuard final
        {
            HANDLE handle{static_cast<HANDLE>(AcquireDesktopUiActiveMutex())};
            ~DesktopGuard() { if (handle) { ReleaseMutex(handle); CloseHandle(handle); } }
            DesktopGuard() = default;
            DesktopGuard(DesktopGuard const&) = delete;
            DesktopGuard& operator=(DesktopGuard const&) = delete;
        };

        std::optional<Options> ParseOptions(std::span<wchar_t* const> arguments)
        {
            Options options;
            for (std::size_t i = 0; i < arguments.size(); ++i)
            {
                const std::wstring_view arg(arguments[i]);
                if (arg == L"--install" && !options.install) options.install = true;
                else if (arg == L"--rotate" && !options.rotate) options.rotate = true;
                else if (arg == L"--fixed-stdin" && !options.readFixed) options.readFixed = true;
                else if (arg == L"--auth" && !options.mode && ++i < arguments.size())
                {
                    const std::wstring_view value(arguments[i]);
                    if (value == L"fixed") options.mode = HostAccessMode::Fixed;
                    else if (value == L"approval") options.mode = HostAccessMode::Approval;
                    else if (value == L"temporary") options.mode = HostAccessMode::Temporary;
                    else return std::nullopt;
                }
                else if (arg == L"--bitrate-kbps" && !options.bitrate && ++i < arguments.size())
                {
                    const std::wstring_view value(arguments[i]);
                    if (value.empty()) return std::nullopt;
                    int number{};
                    for (const wchar_t digit : value)
                    {
                        if (digit < L'0' || digit > L'9' || number > 50000) return std::nullopt;
                        number = number * 10 + digit - L'0';
                    }
                    if (number > 500000 || (number != 0 && number < 2000)) return std::nullopt;
                    options.bitrate = number;
                }
                else return std::nullopt;
            }
            if (options.readFixed && (options.rotate || (options.mode && *options.mode != HostAccessMode::Fixed)))
                return std::nullopt;
            return options;
        }

        int WriteResult(JsonObject const& result, int code)
        {
            const std::string bytes = winrt::to_string(result.Stringify()) + "\n";
            const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
            DWORD written{};
            return output && output != INVALID_HANDLE_VALUE &&
                WriteFile(output, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                written == bytes.size() ? code : 1;
        }

        int Error(std::wstring_view key, int code = 1)
        {
            JsonObject result;
            result.Insert(L"ok", JsonValue::CreateBooleanValue(false));
            result.Insert(L"error", JsonValue::CreateStringValue(key));
            result.Insert(L"message", JsonValue::CreateStringValue(LocalizationService::GetString(key)));
            return WriteResult(result, code);
        }

        std::optional<std::wstring> ReadFixedCode()
        {
            const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
            if (!input || input == INVALID_HANDLE_VALUE || GetFileType(input) == FILE_TYPE_CHAR) return std::nullopt;
            std::string bytes;
            std::array<char, 256> buffer{};
            while (bytes.size() <= 512)
            {
                DWORD read{};
                if (!ReadFile(input, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) return std::nullopt;
                if (!read) break;
                const auto newline = std::find(buffer.begin(), buffer.begin() + read, '\n');
                bytes.append(buffer.begin(), newline);
                if (newline != buffer.begin() + read) break;
            }
            if (bytes.size() > 512) return std::nullopt;
            const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                static_cast<int>(bytes.size()), nullptr, 0);
            if (length <= 0) return std::nullopt;
            std::wstring code(length, L'\0');
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()),
                code.data(), length)) return std::nullopt;
            while (!code.empty() && iswspace(code.back())) code.pop_back();
            const auto first = std::find_if_not(code.begin(), code.end(), [](wchar_t c) { return iswspace(c) != 0; });
            code.erase(code.begin(), first);
            if (code.size() < 4 || code.size() > 128 ||
                std::ranges::any_of(code, [](wchar_t c) { return iswcntrl(c) != 0; })) return std::nullopt;
            return code;
        }

        int Status(SettingsService const& profile, std::optional<std::wstring> const& generated = std::nullopt)
        {
            const bool initialized = profile.HasStoredIdentity();
            const LocalProfile identity = profile.ReadLocalProfile();
            const OsmiumSettings settings = profile.ReadSettings();
            const bool enabled = IsServiceAutoStartEnabled();
            const bool running = enabled && Engine{}.IsSystemServiceRunning();
            JsonObject result;
            result.Insert(L"ok", JsonValue::CreateBooleanValue(true));
            result.Insert(L"initialized", JsonValue::CreateBooleanValue(initialized));
            result.Insert(L"deviceId", initialized ? JsonValue::CreateStringValue(identity.deviceId) : JsonValue::CreateNullValue());
            result.Insert(L"online", JsonValue::CreateBooleanValue(initialized && IsDeviceOnline(identity.deviceSecret)));
            result.Insert(L"serviceEnabled", JsonValue::CreateBooleanValue(enabled));
            result.Insert(L"serviceRunning", JsonValue::CreateBooleanValue(running));
            result.Insert(L"allowRemote", JsonValue::CreateBooleanValue(initialized && settings.AllowRemoteControl));
            const HostAccessMode mode = identity.AccessMode();
            const wchar_t* auth = mode == HostAccessMode::Fixed ? L"fixed" : mode == HostAccessMode::Approval ? L"approval" : L"temporary";
            result.Insert(L"auth", initialized ? JsonValue::CreateStringValue(auth) : JsonValue::CreateNullValue());
            result.Insert(L"bitrateKbps", JsonValue::CreateNumberValue(settings.HostLimitVideoRates ? settings.HostMaxBitrateKbps : 0));
            if (generated) result.Insert(L"generatedCode", JsonValue::CreateStringValue(*generated));
            return WriteResult(result, 0);
        }
    }

    int RunDeploymentCli(std::span<wchar_t* const> arguments)
    {
        try
        {
            const SettingsService profile(ExecutableDirectory());
            const OsmiumSettings initialSettings = profile.ReadSettings();
            LocalizationService::InitializeUiLanguage(initialSettings.Language);
            if (arguments.empty() || (arguments.size() == 1 && std::wstring_view(arguments[0]) == L"--help"))
            {
                JsonObject result;
                result.Insert(L"help", JsonValue::CreateStringValue(LocalizationService::GetString(L"Cli_Help")));
                return WriteResult(result, 0);
            }
            if (arguments.size() == 1 && std::wstring_view(arguments[0]) == L"--status") return Status(profile);
            const std::optional<Options> options = ParseOptions(arguments);
            if (!options) return Error(L"Cli_Input", 2);
            if (!IsCurrentProcessElevated()) return Error(L"Cli_Elevation", 3);
            const DesktopGuard guard;
            if (!guard.handle || IsServiceHostStreaming()) return Error(L"Cli_Busy", 4);
            const bool enabled = IsServiceAutoStartEnabled();
            LocalProfile identity = profile.ReadLocalProfile();
            const bool initialized = profile.HasStoredIdentity();
            if (enabled)
            {
                const SettingsService service(ExecutableDirectory(), GetServiceProfileDirectory(), true);
                if (service.HasStoredIdentity() && service.ReadLocalProfile().deviceId != identity.deviceId)
                    return Error(L"Cli_Conflict", 4);
            }
            std::optional<std::wstring> fixed;
            if (options->readFixed)
            {
                fixed = ReadFixedCode();
                if (!fixed) return Error(L"Cli_Input", 2);
            }
            const bool freshInstall = options->install && !initialized;
            const HostAccessMode mode = options->mode.value_or(
                options->readFixed || freshInstall ? HostAccessMode::Fixed : identity.AccessMode());
            std::optional<std::wstring> generated;
            if (mode == HostAccessMode::Fixed && (options->rotate || (freshInstall && !fixed)))
            {
                generated = DeviceIdentity::GenerateAccessCode(20);
                fixed = generated;
            }
            if (mode == HostAccessMode::Fixed && !fixed && identity.fixedAccessCode.empty())
                return Error(L"Cli_NoCode", 2);

            std::filesystem::create_directories(profile.DataDirectory());
            if (!initialized) profile.EnsureIdentity();
            identity = profile.ReadLocalProfile();
            if (options->rotate && mode != HostAccessMode::Fixed) generated = profile.RegenerateTemporaryAccessCode();
            const winrt::hstring fixedCode = fixed ? winrt::hstring(*fixed) : identity.fixedAccessCode;
            const winrt::hstring policy = identity.refreshPolicy.empty() ? winrt::hstring(L"AfterEachSession") : identity.refreshPolicy;
            profile.SaveAccessCodeSettings(fixedCode, mode == HostAccessMode::Fixed, policy);
            OsmiumSettings settings = profile.ReadSettings();
            settings.RequireApprovalDialog = mode == HostAccessMode::Approval;
            if (options->bitrate)
            {
                const int bitrate = *options->bitrate;
                if (!settings.HostLimitVideoRates && bitrate) settings.HostMaxFps = OsmiumSettings::MaxStreamFps;
                settings.HostLimitVideoRates = bitrate != 0;
                if (bitrate) settings.HostMaxBitrateKbps = bitrate;
            }
            profile.SaveSettings(settings);
            if (options->install && !enabled)
            {
                profile.StageServiceIdentityForElevation();
                const bool installed = EnableServiceAutoStart(profile.DataDirectory());
                DpapiStorage::SecureDeleteFile(profile.DataDirectory() / L"osmium_identity.svc.dat");
                DpapiStorage::SecureDeleteFile(profile.DataDirectory() / L"osmium_account_session.svc.dat");
                if (!installed) return Error(L"Cli_Failed");
            }
            if (enabled || options->install)
            {
                const SettingsService service(ExecutableDirectory(), GetServiceProfileDirectory(), true);
                const LocalProfile serviceIdentity = service.ReadLocalProfile();
                const OsmiumSettings serviceSettings = service.ReadSettings();
                if (!service.HasStoredIdentity() || serviceIdentity.deviceId != identity.deviceId ||
                    serviceIdentity.AccessMode() != mode || serviceSettings.HostLimitVideoRates != settings.HostLimitVideoRates ||
                    serviceSettings.HostMaxBitrateKbps != settings.HostMaxBitrateKbps) return Error(L"Cli_Failed");
                if (enabled) SignalServiceHostYield(false);
            }
            return Status(profile, generated);
        }
        catch (winrt::hresult_error const&) { return Error(L"Cli_Failed"); }
        catch (std::exception const&) { return Error(L"Cli_Failed"); }
    }
}
