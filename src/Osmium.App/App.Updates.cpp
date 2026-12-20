module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml;
import winrt.Windows.Foundation;
import winrt.Osmium.ViewModels;
import winrt.Osmium.UI.Xaml.View.Windows;
import Osmium.Core.AppVersionInfo;
import Osmium.Core.LocalizationService;
import Osmium.Core.OsmiumSettings;
import Osmium.Update.ReleaseIndex;
import Osmium.Update.Models;
import Osmium.Update.UpdateDownloadClient;
import Osmium.UI.Xaml.Services.WindowThemeService;
import Osmium.Core.ServiceAutoStart;
import Osmium.Core.SettingsService;
import Osmium.Core.RemoteSessionCoordinator;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    bool App::ShowUpdateAnnouncement(::Osmium::Update::WindowsRelease const& release)
    {
        if (m_exiting || (m_remoteSessions && m_remoteSessions->HasActiveSessions()) ||
            ::Osmium::Core::IsServiceHostStreaming()) return false;
        using winrt::Osmium::UI::Xaml::View::Windows::UpdateAnnouncementWindow;
        try
        {
            if (m_updateAnnouncementWindow)
            {
                if (m_updateWindowVersion == release.Version)
                {
                    m_updateAnnouncementWindow.Activate();
                    return true;
                }
                CloseUpdateAnnouncement();
            }
            m_updateAnnouncementWindow = UpdateAnnouncementWindow{};
            const auto theme = ::Osmium::UI::Xaml::Services::WindowThemeService::ResolveTheme(m_settingsModel.UiTheme);
            const std::wstring url = release.Archive.Urls.empty() ? std::wstring{} : release.Archive.Urls.front();
            m_updateAnnouncementWindow.Configure(release.Version, release.Build, url, theme);
            ApplyThemeToWindow(m_updateAnnouncementWindow);
            m_updateAnnouncementWindow.Closed([weak = get_weak()](auto const& sender, auto const&)
            {
                const auto app = weak.get();
                const auto window = sender.template try_as<UpdateAnnouncementWindow>();
                if (app && window && app->m_updateAnnouncementWindow == window)
                {
                    app->m_updateAnnouncementWindow = nullptr;
                    app->m_updateWindowVersion.clear();
                }
            });
            m_updateAnnouncementWindow.Activate();
            m_updateWindowVersion = release.Version;
            return true;
        }
        catch (winrt::hresult_error const& error)
        {
            CloseUpdateAnnouncement();
            if (m_logging) m_logging->Warn(winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            CloseUpdateAnnouncement();
            if (m_logging) m_logging->Warn(error.what());
        }
        return false;
    }

    void App::CloseUpdateAnnouncement() noexcept
    {
        const auto window = std::exchange(m_updateAnnouncementWindow, nullptr);
        m_updateWindowVersion.clear();
        if (!window) return;
        try { window.Close(); }
        catch (winrt::hresult_error const&) { OutputDebugStringW(L"Could not close update announcement.\r\n"); }
    }

    void App::TryShowUpdateAnnouncement()
    {
        if (!m_pendingUpdateAnnouncement || m_exiting) return;
        const ::Osmium::Update::WindowsRelease& release = *m_pendingUpdateAnnouncement;
        if (!m_updateAnnouncementManual && m_settingsModel.LastAnnouncedUpdateVersion == release.Version)
        {
            m_pendingUpdateAnnouncement.reset();
            return;
        }
        if (!m_window || !m_window.AppWindow().IsVisible() || !ShowUpdateAnnouncement(release)) return;

        m_settingsModel.LastAnnouncedUpdateVersion = release.Version;
        try
        {
            ::Osmium::Core::SettingsService(::Osmium::Core::ExecutableDirectory()).SaveLastAnnouncedUpdateVersion(release.Version);
        }
        catch (::winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn("Could not save update announcement preference: " + ::winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(std::string("Could not save update announcement preference: ") + error.what());
        }
        m_pendingUpdateAnnouncement.reset();
    }

    void App::RefreshUpdateStatus()
    {
        using ::Osmium::Core::LocalizationService;
        m_settingsViewModel.CanCheckForUpdates(m_updateCheckState != UpdateCheckState::Checking);
        switch (m_updateCheckState)
        {
        case UpdateCheckState::Idle:
            return;
        case UpdateCheckState::Checking:
            m_settingsViewModel.UpdateStatus(LocalizationService::GetString(L"Ui_StateCheckingUpdates"));
            return;
        case UpdateCheckState::UpToDate:
            m_settingsViewModel.UpdateStatus(LocalizationService::GetString(L"Ui_StateUpToDate"));
            return;
        case UpdateCheckState::Failed:
            m_settingsViewModel.UpdateStatus(LocalizationService::GetString(L"About_CheckUpdateFailed"));
            return;
        case UpdateCheckState::Available:
            std::wstring status = LocalizationService::Format(L"Ui_StateUpdateAvailableFmt", std::array{m_availableUpdateVersion});
            if (!m_availableUpdateBuild.empty()) status += L"\n" + m_availableUpdateBuild;
            m_settingsViewModel.UpdateStatus(status);
            return;
        }
    }

    void App::CheckForUpdates(bool manual)
    {
        if (m_updateCheckState == UpdateCheckState::Checking) return;
        m_pendingUpdateAnnouncement.reset();
        m_updateAnnouncementManual = manual;
        m_updateCheckState = UpdateCheckState::Checking;
        RefreshUpdateStatus();
        m_settingsViewModel.UpdateInstallerLinkVisibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
        m_settingsViewModel.UpdatePortableLinkVisibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);

        auto endpoint = m_settingsModel.SignalingServerUrl();
        if (endpoint.starts_with(L"wss://")) endpoint.replace(0, 6, L"https://");
        else if (endpoint.starts_with(L"ws://")) endpoint.replace(0, 5, L"http://");
        while (!endpoint.empty() && endpoint.back() == L'/') endpoint.pop_back();
#if defined(_M_ARM64)
        constexpr std::wstring_view architecture = L"arm64";
#else
        constexpr std::wstring_view architecture = L"x64";
#endif
        const auto version = ::Osmium::Core::AppVersionInfo::Current();
        const std::wstring architectureValue(architecture);
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        std::thread([weak = get_weak(), dispatcher, endpoint = std::move(endpoint), version, architectureValue]
                    {
                        std::optional<::Osmium::Update::WindowsRelease> release;
                        std::string failure;
                        try
                        {
                            const auto envelope = ::Osmium::Update::CheckForWindowsUpdate(endpoint, architectureValue, version);
                            if (envelope)
                            {
                                release = ::Osmium::Update::VerifyEnvelope(*envelope, architectureValue);
                                const auto installedVersion = ::Osmium::Core::AppVersionInfo::ParseFourPart(version);
                                const auto availableVersion = ::Osmium::Core::AppVersionInfo::ParseFourPart(release->Version);
                                if (!installedVersion || !availableVersion || *availableVersion <= *installedVersion) release.reset();
                            }
                        }
                        catch (std::exception const& error)
                        {
                            failure = error.what();
                        }
                        catch (...)
                        {
                            failure = "The update check failed.";
                        }

                        if (!dispatcher) return;
                        dispatcher.TryEnqueue([weak, release = std::move(release), failure = std::move(failure)]() mutable
                                              {
                                                  if (auto self = weak.get())
                                                  {
                                                      if (!failure.empty())
                                                      {
                                                          if (self->m_logging) self->m_logging->Warn(failure);
                                                          self->m_updateCheckState = UpdateCheckState::Failed;
                                                          self->RefreshUpdateStatus();
                                                          return;
                                                      }
                                                      if (!release)
                                                      {
                                                          self->m_updateCheckState = UpdateCheckState::UpToDate;
                                                          self->RefreshUpdateStatus();
                                                          return;
                                                      }

                                                      self->m_updateCheckState = UpdateCheckState::Available;
                                                      self->m_availableUpdateVersion = release->Version;
                                                      self->m_availableUpdateBuild = release->Build;
                                                      self->RefreshUpdateStatus();
                                                      if (!release->Archive.Urls.empty())
                                                      {
                                                          self->m_settingsViewModel.UpdatePortableLinkUri(winrt::Windows::Foundation::Uri(release->Archive.Urls.front()));
                                                          self->m_settingsViewModel.UpdatePortableLinkVisibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
                                                      }
                                                      self->m_pendingUpdateAnnouncement = std::move(release);
                                                      self->TryShowUpdateAnnouncement();
                                                  }
                                              });
                    }).detach();
    }

}
