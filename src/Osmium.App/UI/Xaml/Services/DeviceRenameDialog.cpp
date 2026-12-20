module;

#include "XamlWorkaround.h"
#include "ViewModels/DeviceRenameDialogViewModel.h"

module Osmium.UI.Xaml.Services.DeviceRenameDialog;

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Osmium.ViewModels;
import Osmium.Core.LocalizationService;

namespace Osmium::UI::Xaml::Services
{
    DeviceRenameDialog CreateDeviceRenameDialog(::winrt::Microsoft::UI::Xaml::XamlRoot const& root,
        ::winrt::Microsoft::UI::Xaml::ElementTheme theme, std::wstring_view original, std::wstring_view custom)
    {
        using ::Osmium::Core::LocalizationService;
        const std::array arguments{std::wstring(original)};
        using ViewModelImplementation = ::winrt::Osmium::ViewModels::implementation::DeviceRenameDialogViewModel;
        const ::winrt::com_ptr<ViewModelImplementation> implementation = ::winrt::make_self<ViewModelImplementation>(
            ::winrt::hstring{original}, ::winrt::hstring{custom},
            ::winrt::hstring{LocalizationService::Format(L"Set_DeviceRenameHintFmt", arguments)});
        ::winrt::Osmium::ViewModels::DeviceRenameDialogViewModel viewModel =
            implementation.as<::winrt::Osmium::ViewModels::DeviceRenameDialogViewModel>();
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog;
        dialog.XamlRoot(root);
        dialog.RequestedTheme(theme);
        dialog.Title(::winrt::box_value(::winrt::hstring{LocalizationService::GetString(L"Set_DeviceRenameTitle")}));
        dialog.Content(viewModel);
        dialog.ContentTemplate(::winrt::Microsoft::UI::Xaml::Application::Current().Resources().Lookup(
            ::winrt::box_value(L"DeviceRenameDialogContentTemplate")).as<::winrt::Microsoft::UI::Xaml::DataTemplate>());
        dialog.PrimaryButtonText(LocalizationService::GetString(L"Acc_SaveBtn"));
        if (!custom.empty()) dialog.SecondaryButtonText(LocalizationService::GetString(L"Set_DeviceClearRenameBtn"));
        dialog.CloseButtonText(LocalizationService::GetString(L"Dialog_Cancel"));
        dialog.DefaultButton(::winrt::Microsoft::UI::Xaml::Controls::ContentDialogButton::Primary);
        return {std::move(dialog), std::move(viewModel)};
    }
}
