module;

#include <windows.h>
#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    void App::ShowErrorDialog(std::wstring_view message)
    {
        // The asynchronous operation owns the message after this call returns.
        ShowErrorDialogAsync(std::wstring(message));
    }

    winrt::fire_and_forget App::ShowErrorDialogAsync(std::wstring message)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting) co_return;
        if (!m_window)
        {
            OutputDebugStringW(L"Could not show the error dialog because the main window is unavailable.\r\n");
            co_return;
        }
        try
        {
            co_await m_window.ShowErrorAsync(hstring{message});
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
    }
}
