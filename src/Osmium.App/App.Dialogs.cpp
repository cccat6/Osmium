module;

#include <windows.h>
#include "XamlWorkaround.h"
#include <wil/resource.h>

module Osmium.App;

import std;
import winrt_base;
import winrt.Microsoft.UI.Windowing;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    void App::ShowErrorDialog(std::wstring_view message)
    {
        const ::winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher = m_uiDispatcher;
        if (!dispatcher)
        {
            OutputDebugStringW(L"Cannot show an error before the UI dispatcher is available.\r\n");
            return;
        }
        if (!dispatcher.HasThreadAccess())
        {
            if (!dispatcher.TryEnqueue([weak = get_weak(), message = std::wstring(message)]
            {
                if (const ::winrt::com_ptr<App> app = weak.get()) app->ShowErrorDialog(message);
            }))
                OutputDebugStringW(L"Could not dispatch the error dialog.\r\n");
            return;
        }
        if (m_exiting) return;
        const bool alreadyQueued = std::ranges::any_of(m_errorDialogMessages,
            [message](const std::wstring& queued) { return std::wstring_view(queued) == message; });
        if (alreadyQueued) return;
        m_errorDialogMessages.emplace_back(message);
        if (!m_errorDialogActive) ShowPendingErrorDialogs();
    }

    winrt::fire_and_forget App::ShowPendingErrorDialogs()
    {
        if (m_exiting || m_errorDialogActive || m_errorDialogMessages.empty() || !m_window) co_return;
        m_errorDialogActive = true;
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        const auto reset = wil::scope_exit([this] { m_errorDialogActive = false; });

        while (!m_exiting && m_window && !m_errorDialogMessages.empty())
        {
            try
            {
                const ::winrt::Microsoft::UI::Windowing::AppWindow appWindow = m_window.AppWindow();
                if (!appWindow.IsVisible()) co_return;
                const ::winrt::Microsoft::UI::Windowing::OverlappedPresenter presenter =
                    appWindow.Presenter().try_as<::winrt::Microsoft::UI::Windowing::OverlappedPresenter>();
                if (presenter && presenter.State() == ::winrt::Microsoft::UI::Windowing::OverlappedPresenterState::Minimized) co_return;
            }
            catch (const ::winrt::hresult_error& error)
            {
                OutputDebugStringW(error.message().c_str());
                co_return;
            }
            try
            {
                // Keep the current message in the queue until the dialog closes so
                // repeated reports of the same error do not open another dialog.
                co_await m_window.ShowErrorAsync(hstring{m_errorDialogMessages.front()});
            }
            catch (const ::winrt::hresult_error& error)
            {
                if (m_logging) m_logging->Warn("Could not show the error dialog: " + ::winrt::to_string(error.message()));
                else OutputDebugStringW(error.message().c_str());
            }
            catch (const std::exception& error)
            {
                if (m_logging) m_logging->Warn(std::string("Could not show the error dialog: ") + error.what());
                else OutputDebugStringA(error.what());
            }
            m_errorDialogMessages.pop_front();
        }
        if (m_exiting) m_errorDialogMessages.clear();
    }
}
