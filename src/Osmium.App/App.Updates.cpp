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
import Osmium.Core.RemoteSessionCoordinator;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    void App::ShowUpdateAnnouncement(::Osmium::Update::WindowsRelease const& release)
    {
        if (m_exiting || (m_remoteSessions && m_remoteSessions->HasActiveSessions()) ||
            ::Osmium::Core::IsServiceHostStreaming()) return;
        using winrt::Osmium::UI::Xaml::View::Windows::UpdateAnnouncementWindow;
        try
        {
            if (m_updateAnnouncementWindow)
            {
                m_updateAnnouncementWindow.Activate();
                return;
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
                if (app && window && app->m_updateAnnouncementWindow == window) app->m_updateAnnouncementWindow = nullptr;
            });
            m_updateAnnouncementWindow.Activate();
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
    }

    void App::CloseUpdateAnnouncement() noexcept
    {
        const auto window = std::exchange(m_updateAnnouncementWindow, nullptr);
        if (!window) return;
        try { window.Close(); }
        catch (winrt::hresult_error const&) { OutputDebugStringW(L"Could not close update announcement.\r\n"); }
    }

    void App::CheckForUpdates()
    {
        if (m_checkingForUpdates) return;
        m_checkingForUpdates = true;
        m_settingsViewModel.UpdateStatus(::Osmium::Core::LocalizationService::GetString(L"Ui_StateCheckingUpdates"));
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
                        std::wstring failure;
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
                            failure = winrt::to_hstring(error.what()).c_str();
                        }
                        catch (...)
                        {
                            failure = L"The update check failed.";
                        }

                        if (!dispatcher) return;
                        dispatcher.TryEnqueue([weak, release = std::move(release), failure = std::move(failure)]() mutable
                                              {
                                                  if (auto self = weak.get())
                                                  {
                                                      self->m_checkingForUpdates = false;
                                                      if (!failure.empty())
                                                      {
                                                          self->m_settingsViewModel.UpdateStatus(failure);
                                                          return;
                                                      }
                                                      if (!release)
                                                      {
                                                          self->m_settingsViewModel.UpdateStatus(::Osmium::Core::LocalizationService::GetString(L"Ui_StateUpToDate"));
                                                          return;
                                                      }

                                                      std::wstring status = ::Osmium::Core::LocalizationService::Format(L"Ui_StateUpdateAvailableFmt", std::array{release->Version});
                                                      if (!release->Build.empty()) status += L"\n" + release->Build;
                                                      self->m_settingsViewModel.UpdateStatus(status);
                                                      if (!release->Archive.Urls.empty())
                                                      {
                                                          self->m_settingsViewModel.UpdatePortableLinkUri(winrt::Windows::Foundation::Uri(release->Archive.Urls.front()));
                                                          self->m_settingsViewModel.UpdatePortableLinkVisibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
                                                      }
                                                      self->ShowUpdateAnnouncement(*release);
                                                  }
                                              });
                    }).detach();
    }

}
