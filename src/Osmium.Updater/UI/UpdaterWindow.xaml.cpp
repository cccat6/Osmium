#include <windows.h>
#include "XamlGeneratedWorkaround.h"
#include "UpdaterWindow.xaml.h"
#if __has_include("UI/UpdaterWindow.g.cpp")
#include "UI/UpdaterWindow.g.cpp"
#endif

import std;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Windowing;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::Updater::UI::implementation
{
    UpdaterWindow::UpdaterWindow()
    {
        InitializeComponent();
        Title(winrt::hstring(::Osmium::Core::LocalizationService::GetString(L"FastUpdate_Title")));
        StatusText().Text(winrt::hstring(::Osmium::Core::LocalizationService::GetString(L"FastUpdate_Starting")));
        SetCanSkip(false);
        RetryButton().Content(winrt::box_value(winrt::hstring{::Osmium::Core::LocalizationService::GetString(L"FastUpdate_Retry")}));
        CloseButton().Content(winrt::box_value(winrt::hstring{::Osmium::Core::LocalizationService::GetString(L"Dialog_Close")}));
        AppWindow().Closing([weak = get_weak()](auto const&, auto const& args)
        {
            if (const auto self = weak.get(); self && self->m_running)
            {
                args.Cancel(true);
                self->cancelRequested_(*self, nullptr);
                self->CancelButton().IsEnabled(false);
            }
        });
    }

    void UpdaterWindow::SetCanSkip(bool value)
    {
        CancelButton().Content(winrt::box_value(winrt::hstring{
            ::Osmium::Core::LocalizationService::GetString(value ? L"FastUpdate_Skip" : L"FastUpdate_Cancel")}));
    }

    void UpdaterWindow::SetStatus(winrt::hstring const& value)
    {
        StatusText().Text(value);
    }

    void UpdaterWindow::SetVersion(winrt::hstring const& value)
    {
        VersionText().Text(value);
    }

    void UpdaterWindow::SetProgress(double value)
    {
        ProgressIndicator().IsIndeterminate(false);
        ProgressIndicator().Value(std::clamp(value, 0.0, 100.0));
    }

    void UpdaterWindow::Finish(winrt::hstring const& value)
    {
        m_running = false;
        SetStatus(value);
        ProgressIndicator().IsIndeterminate(false);
        CancelButton().Visibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
        RetryButton().Visibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
        CloseButton().Visibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
    }

    void UpdaterWindow::Fail(winrt::hstring const& value)
    {
        m_running = false;
        SetStatus(value);
        ProgressIndicator().IsIndeterminate(false);
        CancelButton().Visibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
        RetryButton().Visibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
        CloseButton().Visibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
    }

    void UpdaterWindow::CancelButton_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args)
    {
        cancelRequested_(*this, args);
        CancelButton().IsEnabled(false);
    }

    void UpdaterWindow::RetryButton_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args)
    {
        retryRequested_(*this, args);
    }

    void UpdaterWindow::CloseButton_Click(winrt::Windows::Foundation::IInspectable const&, winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        Close();
    }
}