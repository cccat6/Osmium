#pragma once

import winrt.Osmium.ViewModels;
import Osmium.UI.Shell.TrimmedToolTipController;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Microsoft.UI.Xaml.Media.Animation;
#include "UI/Xaml/View/Pages/SettingsPage.g.h"

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    struct SettingsPage : SettingsPageT<SettingsPage>
    {
        SettingsPage();
        ::winrt::Microsoft::UI::Xaml::Visibility BooleanVisibility(bool value) const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility InverseBooleanVisibility(bool value) const noexcept;
        void RefreshDevicesIfSelected();
        void ManagedDeviceAction_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void ManagedDevicePageAction_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void ResetVideoBitrate_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void CustomVideoFormat_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        ::winrt::fire_and_forget ShowCustomVideoFormat(bool resolution);
        void LocalDeviceAlias_LostFocus(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void BackgroundSource_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void AccentSwatch_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void WindowAccent_Opened(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Windows::Foundation::IInspectable const& args);
        void WindowAccent_Closed(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Windows::Foundation::IInspectable const& args);
        void DeviceSidebar_Toggled(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void SettingsTabViewport_SizeChanged(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::SizeChangedEventArgs const& args);
        void SettingsNavigation_SelectionChanged(Microsoft::UI::Xaml::Controls::NavigationView const&,
            Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const& args);
        void LanguagePreference_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender,
            Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& args);
        void ThemePreference_SelectionChanged(winrt::Windows::Foundation::IInspectable const& sender,
            Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const& args);
        winrt::Osmium::ViewModels::SettingsViewModel ViewModel() const { return m_viewModel; }

    private:
        void HostSettings_PropertyChanged(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args);
        ::winrt::Microsoft::UI::Xaml::Data::INotifyPropertyChanged::PropertyChanged_revoker m_hostSettingsChanged;
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_tabAnimation{nullptr};
        int m_currentTabIndex{-1};
        uint32_t m_openingAccent{};
        ::Osmium::UI::Shell::TrimmedToolTipController m_updateStatusToolTip;
        ::Osmium::UI::Shell::TrimmedToolTipController m_logStatusToolTip;
        ::Osmium::UI::Shell::TrimmedToolTipController m_wakeResultToolTip;
        winrt::Osmium::ViewModels::SettingsViewModel m_viewModel;
    };
}

namespace winrt::Osmium::UI::Xaml::View::Pages::factory_implementation
{
    struct SettingsPage : SettingsPageT<SettingsPage, implementation::SettingsPage> {};
}
