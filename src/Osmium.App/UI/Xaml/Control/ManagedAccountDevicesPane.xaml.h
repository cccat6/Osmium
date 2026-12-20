#pragma once

import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Osmium.ViewModels;
#include "UI/Xaml/Control/ManagedAccountDevicesPane.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct ManagedAccountDevicesPane : ManagedAccountDevicesPaneT<ManagedAccountDevicesPane>
    {
        ManagedAccountDevicesPane();
        ::winrt::Osmium::ViewModels::AccountViewModel ViewModel() const;
        void ViewModel(::winrt::Osmium::ViewModels::AccountViewModel const& value);
        static Microsoft::UI::Xaml::DependencyProperty ViewModelProperty();
        ::winrt::Osmium::ViewModels::SettingsViewModel Settings() const;
        void Settings(::winrt::Osmium::ViewModels::SettingsViewModel const& value);
        static Microsoft::UI::Xaml::DependencyProperty SettingsProperty();
        Microsoft::UI::Xaml::Visibility AccountVisibility(bool value) const noexcept;
        Microsoft::UI::Xaml::Visibility SignedOutVisibility(bool value) const noexcept;
        void ManagedDeviceAction_Click(::winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ManagedDevicePageAction_Click(::winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void DeviceSidebar_Toggled(::winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct ManagedAccountDevicesPane : ManagedAccountDevicesPaneT<ManagedAccountDevicesPane, implementation::ManagedAccountDevicesPane> {};
}
