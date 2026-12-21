module;

#include "XamlWorkaround.h"
#include "ViewModels/SettingsViewModel.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Windowing;
import winrt.Windows.UI.ViewManagement;
import winrt.Microsoft.Windows.AppLifecycle;
import winrt.WinUI3Package;
import winrt.Osmium.UI.Xaml.View.Windows;
import winrt.Osmium.ViewModels;
import winrt.Osmium.UI.Xaml.Control;
import winrt.Osmium.UI.Shell;
import Osmium.Core.AccountModels;
import Osmium.Core.AccountService;
import Osmium.Core.LocalizationService;
import Osmium.Core.LoggingService;
import Osmium.Core.OsmiumSettings;
import Osmium.Core.RemoteSessionCoordinator;
import Osmium.Core.SettingsService;
import Osmium.Helpers.ThemeHelper;
import Osmium.Helpers.WindowHelper;
import Osmium.UI.Xaml.Services.WindowThemeService;
import Osmium.UI.Shell.PopupCornerHelper;
import Osmium.UI.Xaml.View.Windows.AccountChallengePresenter;

namespace winrt::Osmium::implementation
{
    namespace
    {
        // Independent UI sections can be unloaded while their labels are refreshed.
        template<typename F>
            requires std::invocable<F>
        void RefreshLocalization(bool& incomplete, ::Osmium::Core::LoggingService* logging, std::string_view section, F&& action)
        {
            try
            {
                std::invoke(std::forward<F>(action));
            }
            catch (::winrt::hresult_error const& error)
            {
                incomplete = true;
                if (logging) logging->Warn(std::format("Could not refresh {} localization: {}", section, ::winrt::to_string(error.message())));
            }
            catch (std::exception const& error)
            {
                incomplete = true;
                if (logging) logging->Warn(std::format("Could not refresh {} localization: {}", section, error.what()));
            }
        }
    }

    void App::InitializeSystemAppearance()
    {
        if (m_systemColorSettings || !m_window) return;
        try
        {
            const ::winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher = m_window.DispatcherQueue();
            m_systemColorSettings = ::winrt::Windows::UI::ViewManagement::UISettings{};
            // ColorValuesChanged can arrive on a background thread.
            m_systemColorsChanged = m_systemColorSettings.ColorValuesChanged(::winrt::auto_revoke,
                [weak = get_weak(), dispatcher](auto const&, auto const&)
                {
                    if (dispatcher) dispatcher.TryEnqueue([weak]
                    {
                        if (const ::winrt::com_ptr<App> app = weak.get(); app && !app->m_exiting)
                            app->ApplyWindowAccent();
                    });
                });
        }
        catch (const ::winrt::hresult_error& error)
        {
            m_systemColorSettings = nullptr;
            if (m_logging) m_logging->Warn("Could not monitor system colors: " + ::winrt::to_string(error.message()));
            else OutputDebugStringW(error.message().c_str());
        }
    }

    void App::ApplyUiDisplayMode()
    {
        if (!m_window) return;
        using namespace ::winrt::Microsoft::UI::Windowing;
        try
        {
            const AppWindow appWindow = m_window.AppWindow();
            const AppWindowPresenter presenter = appWindow.Presenter();
            if (m_settingsModel.UiDisplayMode == ::Osmium::Core::UiWindowDisplayMode::Fullscreen)
            {
                if (presenter.Kind() != AppWindowPresenterKind::FullScreen)
                    appWindow.SetPresenter(AppWindowPresenterKind::FullScreen);
                return;
            }

            if (presenter.Kind() != AppWindowPresenterKind::Overlapped)
                appWindow.SetPresenter(AppWindowPresenterKind::Overlapped);
            const OverlappedPresenter overlapped = appWindow.Presenter().as<OverlappedPresenter>();
            if (m_settingsModel.UiDisplayMode == ::Osmium::Core::UiWindowDisplayMode::Maximized)
            {
                if (overlapped.State() != OverlappedPresenterState::Maximized) overlapped.Maximize();
            }
            else if (overlapped.State() != OverlappedPresenterState::Restored) overlapped.Restore();
        }
        catch (::winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn("Could not apply the configured main-window display mode: " + ::winrt::to_string(error.message()));
        }
    }

    void App::RefreshLocalizedState()
    {
        using ::Osmium::Core::LocalizationService;
        const auto refresh = [this](std::string_view section, auto&& action)
        {
            RefreshLocalization(m_localizationRefreshIncomplete, m_logging.get(), section, std::forward<decltype(action)>(action));
        };
        refresh("connection labels", [&]
        {
            m_remoteConnectViewModel.DeviceDetailsButtonText(LocalizationService::GetString(L"Peer_DeviceDetails"));
        });
        refresh("update status", [&] { RefreshUpdateStatus(); });
        refresh("log status", [&] { RefreshLocalLogStatus(); });
        refresh("login history", [&] { UpdateAccountHistoryPresentation(false); });
        refresh("remote history", [&] { UpdateAccountHistoryPresentation(true); });
        refresh("service status", [&] { UpdateSystemServiceStatus(m_systemServiceStatus); });
        refresh("profile", [&] { UpdateProfilePresentation(m_profileDisplayState); });
        if (m_overviewViewModel) refresh("home", [&] { RefreshHomeHostPresentation(); });
        if (m_window) refresh("LAN page", [&] { m_window.RefreshLanLocalization(); });
        refresh("touch layouts", [&] { RefreshTouchLayoutLabels(); });
        refresh("connection status", [&] { RefreshConnectCooldown(true); });
        refresh("account", [&] { m_accountViewModel.RefreshAccountLocalization(); });
        refresh("about", [&]
        {
            ::winrt::get_self<::winrt::Osmium::ViewModels::implementation::SettingsViewModel>(m_settingsViewModel)->RefreshAboutLocalization();
        });
        refresh("background settings", [&] { m_settingsViewModel.RefreshBackgroundLocalization(); });
        refresh("video settings", [&] { m_settingsViewModel.RefreshVideoLocalization(); });
        refresh("language status", [&]
        {
            m_settingsViewModel.LanguageRestartRequired(m_localizationRefreshIncomplete ||
                m_settingsModel.Language != m_appliedLanguagePreference);
        });
    }

    void App::SaveLanguagePreference()
    {
        if (!m_appearancePreferencesInitialized || m_exiting) return;
        const auto index = std::clamp(m_settingsViewModel.LanguageIndex(), 0, 2);
        const std::wstring language = index == 1 ? L"zh-CN" : index == 2 ? L"en-US" : L"auto";
        if (language == m_settingsModel.Language)
        {
            if (m_localizationRefreshIncomplete) ApplyLanguagePreference(language);
            else RefreshLocalizedState();
            return;
        }

        try
        {
            ::Osmium::Core::SettingsService(::Osmium::Core::ExecutableDirectory()).SaveLanguagePreference(winrt::hstring{ language });
        }
        catch (winrt::hresult_error const& error)
        {
            const auto currentIndex = m_settingsModel.Language == L"zh-CN" ? 1 : m_settingsModel.Language == L"en-US" ? 2 : 0;
            m_settingsViewModel.LanguageIndex(currentIndex);
            ShowErrorDialog(error.message());
            return;
        }
        catch (std::exception const& error)
        {
            const auto currentIndex = m_settingsModel.Language == L"zh-CN" ? 1 : m_settingsModel.Language == L"en-US" ? 2 : 0;
            m_settingsViewModel.LanguageIndex(currentIndex);
            ShowErrorDialog(winrt::to_hstring(error.what()));
            return;
        }

        m_settingsModel.Language = language;
        ApplyLanguagePreference(language);
    }

    void App::ApplyLanguagePreference(std::wstring_view language)
    {
        m_localizationRefreshIncomplete = false;
        bool languageApplied = false;
        const auto refresh = [this](std::string_view section, auto&& action)
        {
            RefreshLocalization(m_localizationRefreshIncomplete, m_logging.get(), section, std::forward<decltype(action)>(action));
        };
        refresh("UI language", [&]
        {
            m_activeUiLanguage = ::Osmium::Core::LocalizationService::ApplyUiLanguage(language);
            languageApplied = true;
        });

        if (languageApplied)
        {
            refresh("XAML", [&]
            {
                if (!::winrt::Osmium::UI::Xaml::Control::LiveLocalization::Refresh(::winrt::hstring{m_activeUiLanguage}))
                    m_localizationRefreshIncomplete = true;
            });
            refresh("device summary", [&] { RefreshDeviceSummary(); });
            refresh("peer details", [&] { RefreshPeerDetails(); });
            refresh("GPU options", [&]
            {
                if (m_settingsViewModel && m_settingsViewModel.EncoderGpuOptions().Size()) RefreshGpuOptions();
            });
            refresh("account devices", [&]
            {
                if (m_account && m_account->IsLoggedIn()) ApplyAccountDeviceList(m_account->Devices());
            });
            refresh("managed device labels", [&] { RefreshManagedDeviceLabels(); });
            refresh("account history", [&] { RefreshAccountHistoryLanguage(); });
            refresh("message previews", [&] { RefreshMessagePreviews(); });
            refresh("message preview content", [&] { RefreshMessagePreviewLanguages(); });
            refresh("message status", [&] { RefreshMessageCenterStatus(); });
            refresh("message list", [&] { RenderMessageCenter(); });
            // Login alerts are localized by the service when the page is fetched.
            if (m_messageCenter) refresh("message language", [&] { RefreshMessageCenter(false, false); });
            if (m_window) refresh("sidebar", [&] { RefreshSidebarNavigation(); });

            const auto refreshWindow = [&refresh](auto const& window, std::string_view section)
            {
                if (window) refresh(section, [&] { window.RefreshLocalizedLabels(); });
            };
            refreshWindow(m_announcementWindow, "announcement");
            refreshWindow(m_updateAnnouncementWindow, "update announcement");
            for (const auto& [id, window] : m_shellWindows) refreshWindow(window, "shell assistance");
            for (const auto& [id, window] : m_remoteTerminalWindows) refreshWindow(window, "terminal");
            refreshWindow(m_remoteSessionWindow, "session");
            refreshWindow(m_pendingRemoteConnectionWindow, "pending session");
            for (const auto& [id, window] : m_clientSessionWindows) refreshWindow(window, "client session");
        }

        if (languageApplied && !m_localizationRefreshIncomplete) m_appliedLanguagePreference = language;
        RefreshLocalizedState();
    }

    void App::SaveThemePreference()
    {
        if (!m_appearancePreferencesInitialized || m_exiting) return;
        const auto index = std::clamp(m_settingsViewModel.ThemeIndex(), 0, 2);
        const auto preference = index == 1 ? ::Osmium::Core::AppThemePreference::Dark :
            index == 2 ? ::Osmium::Core::AppThemePreference::System : ::Osmium::Core::AppThemePreference::Light;
        if (preference == m_settingsModel.UiTheme) return;
        const auto previous = m_settingsModel.UiTheme;
        const auto previousIndex = previous == ::Osmium::Core::AppThemePreference::Dark ? 1 :
            previous == ::Osmium::Core::AppThemePreference::System ? 2 : 0;
        try
        {
            ::Osmium::Helpers::ThemeHelper::RootTheme(
                ::Osmium::UI::Xaml::Services::WindowThemeService::ResolveTheme(preference));
        }
        catch (winrt::hresult_error const& error)
        {
            m_settingsViewModel.ThemeIndex(previousIndex);
            ShowErrorDialog(error.message());
            return;
        }
        catch (std::exception const& error)
        {
            m_settingsViewModel.ThemeIndex(previousIndex);
            ShowErrorDialog(winrt::to_hstring(error.what()));
            return;
        }

        // Persistence succeeded. Keep that choice selected even if a transient XAML window cannot refresh.
        m_settingsModel.UiTheme = preference;
        try
        {
            // Theme is safe to apply in place; WindowThemeService updates the main window and each window
            // already owned by App, while System mode returns caption colors to Windows.
            ApplyThemeToManagedWindows();
        }
        catch (winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn(std::string("Theme was saved, but a window could not refresh: ") + winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(std::string("Theme was saved, but a window could not refresh: ") + error.what());
        }
    }

    void App::ApplyThemeToWindow(winrt::Microsoft::UI::Xaml::Window const& window)
    {
        ::Osmium::Helpers::WinUIWindowHelper::WindowHelper::TrackWindow(window);
        ::Osmium::UI::Xaml::Services::WindowThemeService::Apply(
            window, ::Osmium::UI::Xaml::Services::WindowThemeService::ResolveTheme(m_settingsModel.UiTheme));
        ::Osmium::UI::Shell::AttachPopupCornerBehavior(window);
    }

    void App::ApplyThemeToManagedWindows()
    {
        const auto theme = ::Osmium::UI::Xaml::Services::WindowThemeService::ResolveTheme(m_settingsModel.UiTheme);
        const auto refresh = [this](std::string_view section, auto&& action)
        {
            try { std::invoke(std::forward<decltype(action)>(action)); }
            catch (const ::winrt::hresult_error& error)
            {
                if (m_logging) m_logging->Warn(std::format("Could not refresh {} theme: {}", section, ::winrt::to_string(error.message())));
                else OutputDebugStringW(error.message().c_str());
            }
            catch (const std::exception& error)
            {
                if (m_logging) m_logging->Warn(std::format("Could not refresh {} theme: {}", section, error.what()));
                else OutputDebugStringA(error.what());
            }
        };
        // A window can close while another window's theme is being applied.
        refresh("tracked windows", [] { ::Osmium::Helpers::WinUIWindowHelper::WindowHelper::RefreshWindowThemes(); });
        refresh("main window", [&]
        {
            if (m_window)
            {
                m_window.ApplyTheme(theme);
                ::Osmium::UI::Xaml::Services::WindowThemeService::Apply(m_window.Window(), theme);
            }
        });
        refresh("account dialog", [&] { if (m_captchaPresenter) m_captchaPresenter->UpdateTheme(theme); });

        const auto applyWindow = [&refresh, this](const auto& window)
        {
            if (window) refresh("window", [&] { ApplyThemeToWindow(window); });
        };
        applyWindow(m_remoteSessionWindow);
        applyWindow(m_pendingRemoteConnectionWindow);
        for (const auto& [sessionId, window] : m_clientSessionWindows) applyWindow(window);
        applyWindow(m_announcementWindow);
        applyWindow(m_updateAnnouncementWindow);
        for (const auto& [id, preview] : m_messagePreviews) applyWindow(preview.window);
        applyWindow(m_trayIcon);
        for (const auto& [ruleId, window] : m_shellWindows) applyWindow(window);
        for (const auto& [sessionId, window] : m_remoteTerminalWindows) applyWindow(window);
    }

    void App::RestartForLanguage()
    {
        if (m_exiting || !m_settingsViewModel.LanguageRestartRequired()) return;
        using ::Osmium::Core::LocalizationService;
        if (m_remoteConnectViewModel.IsConnecting() || (m_remoteSessions && m_remoteSessions->HasActiveSessions()))
        {
            ShowErrorDialog(hstring{ LocalizationService::GetString(L"Settings_LanguageRestartActiveSession") });
            return;
        }
        try
        {
            // The Windows App SDK restart API supports unpackaged Win32 apps and relaunches synchronously.
            // For this API, a returned value means restart failed; a successful restart ends the current process.
            // 非打包程序可用同一重启 API；成功时进程会退出，返回则按失败处理。
            winrt::Microsoft::Windows::AppLifecycle::AppInstance::Restart(L"");
            ShowErrorDialog(hstring{ LocalizationService::GetString(L"Settings_LanguageRestartFailed") });
        }
        catch (winrt::hresult_error const& error)
        {
            ShowErrorDialog(error.message());
        }
    }
}
