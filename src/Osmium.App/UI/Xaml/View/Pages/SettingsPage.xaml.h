#pragma once

import winrt.Osmium.ViewModels;
import Osmium.UI.Shell.TrimmedToolTipController;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Media.Animation;
#include "UI/Xaml/View/Pages/SettingsPage.g.h"

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    struct SettingsPage : SettingsPageT<SettingsPage>
    {
        SettingsPage();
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
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_tabAnimation{nullptr};
        int m_currentTabIndex{-1};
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
