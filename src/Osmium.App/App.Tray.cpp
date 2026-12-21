module;

#include <windows.h>
#include "XamlWorkaround.h"
#include "UI/Shell/NotifyIconXamlHostWindow.xaml.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Windowing;
import winrt.WinUI3Package;
import Osmium.Core.Engine;
import Osmium.Core.StartupService;
import Osmium.Core.RemoteSessionCoordinator;

namespace winrt::Osmium::implementation
{
    void App::InitializeTrayIcon()
    {
        using winrt::Osmium::UI::Shell::NotifyIconXamlHostWindow;
        using TrayHost = winrt::Osmium::UI::Shell::implementation::NotifyIconXamlHostWindow;
        winrt::Osmium::UI::Shell::implementation::TrayActions trayActions;
        trayActions.OpenWindow = [weak = get_weak()]
            {
                if (auto app = weak.get()) app->ShowMainWindow();
            };
        trayActions.SetAutoStart = [weak = get_weak()](bool enabled)
            {
                if (auto app = weak.get())
                {
                    if (::Osmium::Core::SetAutoStartEnabled(enabled))
                        app->m_settingsViewModel.AutoStart(enabled);
                }
            };
        trayActions.GetMenuState = [weak = get_weak()]
            {
                const ::winrt::com_ptr<App> app = weak.get();
                return ::winrt::Osmium::UI::Shell::implementation::TrayMenuState{
                    ::Osmium::Core::IsAutoStartEnabled(),
                    app && app->m_remoteSessions && app->m_remoteSessions->IsHostStreaming()
                };
            };
        trayActions.Disconnect = [weak = get_weak()]
            {
                if (auto app = weak.get())
                {
                    if (app->m_remoteSessions) app->m_remoteSessions->StopHostSessions();
                    if (app->m_remoteSessions) app->m_remoteSessions->StopClientSessions();
                }
            };
        trayActions.Exit = [weak = get_weak()]
            {
                if (auto app = weak.get())
                {
                    const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
                    if (dispatcher) dispatcher.TryEnqueue([weak]
                                                          {
                                                              if (auto target = weak.get()) target->RequestExit();
                                                          });
                }
            };
        try
        {
            m_trayIcon = NotifyIconXamlHostWindow{};
            const auto iconPath = ::Osmium::Core::ExecutableDirectory() / L"osmium.ico";
            winrt::get_self<TrayHost>(m_trayIcon)->Configure(winrt::hstring(iconPath.native()), std::move(trayActions));
            m_trayIcon.Show();
        }
        catch (winrt::hresult_error const& error)
        {
            RemoveTrayIcon();
            const auto message = L"Osmium could not show the tray icon: " + std::wstring(error.message()) + L"\r\n";
            OutputDebugStringW(message.c_str());
        }
    }

    void App::ShowMainWindow()
    {
        if (m_exiting || !m_window) return;
        const auto appWindow = m_window.AppWindow();
        if (auto presenter = appWindow.Presenter().try_as<winrt::Microsoft::UI::Windowing::OverlappedPresenter>();
            presenter && presenter.State() == winrt::Microsoft::UI::Windowing::OverlappedPresenterState::Minimized)
            presenter.Restore();
        appWindow.Show();
        m_window.Activate();
        if (!m_errorDialogMessages.empty()) ShowPendingErrorDialogs();
        if (m_pendingUpdateAnnouncement) TryShowUpdateAnnouncement();
    }

    void App::RemoveTrayIcon() noexcept
    {
        if (!m_trayIcon) return;
        const auto tray = std::exchange(m_trayIcon, nullptr);
        winrt::get_self<winrt::Osmium::UI::Shell::implementation::NotifyIconXamlHostWindow>(tray)->Remove();
    }
}
