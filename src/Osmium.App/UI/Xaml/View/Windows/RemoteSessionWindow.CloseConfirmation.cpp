#include <windows.h>
#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/RemoteSessionWindow.xaml.h"

import std;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Windowing;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    void RemoteSessionWindow::OnWindowClosing(
        Microsoft::UI::Windowing::AppWindow const&, Microsoft::UI::Windowing::AppWindowClosingEventArgs const& args)
    {
        if (!m_confirmRemoteWindowClose || m_closeConfirmed || m_closed || m_connectionFailed || !Root().XamlRoot()) return;
        if (m_closeConfirmationOpen)
        {
            args.Cancel(true);
            return;
        }

        m_closeConfirmationOpen = true;
        try
        {
            // Show the dialog after the system closing event has returned.
            if (DispatcherQueue().TryEnqueue([weak = get_weak()]
                {
                    if (const auto self = weak.get()) self->ConfirmWindowClose();
                }))
            {
                args.Cancel(true);
                return;
            }
        }
        catch (::winrt::hresult_error const& error)
        {
            OutputDebugStringW((L"Could not queue close confirmation: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
        m_closeConfirmationOpen = false;
    }

    ::winrt::fire_and_forget RemoteSessionWindow::ConfirmWindowClose()
    {
        [[maybe_unused]] const ::winrt::com_ptr<RemoteSessionWindow> lifetime = get_strong();
        try
        {
            if (!m_closed && !m_connectionFailed)
            {
                const ::winrt::Microsoft::UI::Xaml::XamlRoot root = Root().XamlRoot();
                if (root)
                {
                    ReleaseInput();
                    SyncKeyboardCapture();
                    const ::winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog =
                        Root().Resources().Lookup(box_value(L"ConfirmWindowCloseDialog")).as<::winrt::Microsoft::UI::Xaml::Controls::ContentDialog>();
                    using ::Osmium::Core::LocalizationService;
                    dialog.XamlRoot(root);
                    dialog.RequestedTheme(Root().ActualTheme());
                    dialog.Title(box_value(hstring{LocalizationService::GetString(L"Session_ConfirmWindowCloseTitle")}));
                    dialog.PrimaryButtonText(hstring{LocalizationService::GetString(L"Session_DisconnectBtn")});
                    dialog.CloseButtonText(hstring{LocalizationService::GetString(L"Dialog_Cancel")});
                    dialog.Content(box_value(hstring{LocalizationService::GetString(L"Session_ConfirmWindowCloseMessage")}));
                    dialog.ContentTemplate(Root().Resources().Lookup(box_value(L"ConfirmWindowCloseContent"))
                        .as<::winrt::Microsoft::UI::Xaml::DataTemplate>());
                    if (co_await dialog.ShowAsync() == ::winrt::Microsoft::UI::Xaml::Controls::ContentDialogResult::Primary && !m_closed)
                    {
                        m_closeConfirmed = true;
                        Close();
                    }
                }
            }
        }
        catch (::winrt::hresult_error const& error)
        {
            m_closeConfirmed = false;
            OutputDebugStringW((L"Could not confirm window close: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
        catch (std::exception const& error)
        {
            m_closeConfirmed = false;
            OutputDebugStringA(error.what());
        }
        m_closeConfirmationOpen = false;
        if (!m_closed && !m_closeConfirmed)
        {
            try { SyncKeyboardCapture(); }
            catch (::winrt::hresult_error const& error)
            {
                OutputDebugStringW((L"Could not restore window focus: " + std::wstring(error.message()) + L"\r\n").c_str());
            }
        }
    }
}
