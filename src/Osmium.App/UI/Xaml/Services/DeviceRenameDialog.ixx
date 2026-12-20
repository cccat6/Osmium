export module Osmium.UI.Xaml.Services.DeviceRenameDialog;

import std;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Osmium.ViewModels;

export namespace Osmium::UI::Xaml::Services
{
    struct DeviceRenameDialog final
    {
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialog m_dialog;
        ::winrt::Osmium::ViewModels::DeviceRenameDialogViewModel m_viewModel;
    };

    DeviceRenameDialog CreateDeviceRenameDialog(::winrt::Microsoft::UI::Xaml::XamlRoot const& root,
        ::winrt::Microsoft::UI::Xaml::ElementTheme theme, std::wstring_view original, std::wstring_view custom);
}
