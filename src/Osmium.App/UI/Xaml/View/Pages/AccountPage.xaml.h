#pragma once

import winrt.Osmium.ViewModels;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Microsoft.UI.Xaml.Media.Animation;
#include "UI/Xaml/View/Pages/AccountPage.g.h"

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    struct AccountPage : AccountPageT<AccountPage>
    {
        void InitializeComponent();
        void SelectTab(hstring const& tab);
        void AuthInput_KeyDown(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
        void AuthAdvance_Click(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void AuthSubmit_Click(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void AccountStatus_Closing(::winrt::Microsoft::UI::Xaml::Controls::InfoBar const& sender,
            ::winrt::Microsoft::UI::Xaml::Controls::InfoBarClosingEventArgs const& args);
        void AgreementLink_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void SignOut_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OpenSecurityDialog_Click(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        winrt::Osmium::ViewModels::AccountViewModel ViewModel() const { return m_viewModel; }
        Microsoft::UI::Xaml::Visibility AccountVisibility(bool signedIn) const noexcept;
        bool CanLoadHistory(bool loading) const noexcept { return !loading; }
        Microsoft::UI::Xaml::Visibility SignInVisibility(bool signedIn) const noexcept;
        void AccountNavigation_SelectionChanged(Microsoft::UI::Xaml::Controls::NavigationView const&,
            Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const& args);
        void ManagedDeviceAction_Click(winrt::Windows::Foundation::IInspectable const& sender,
            Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void ManagedDevicePageAction_Click(winrt::Windows::Foundation::IInspectable const& sender,
            Microsoft::UI::Xaml::RoutedEventArgs const& args);

    private:
        void AuthViewModel_PropertyChanged(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args);
        void PresentAuthStep();
        void ApplyAccountTab(hstring const& tag);
        ::winrt::fire_and_forget ShowSecurityDialog(::winrt::hstring kind);
        ::winrt::fire_and_forget ShowSignOutDialog();
        bool m_securityDialogOpen{};
        ::winrt::Microsoft::UI::Xaml::Data::INotifyPropertyChanged::PropertyChanged_revoker m_authChanged;
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_authAnimation{nullptr};
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_tabAnimation{nullptr};
        int m_currentTabIndex{-1};
        double m_lastAuthStep{};
        winrt::Osmium::ViewModels::AccountViewModel m_viewModel;
    };
}

namespace winrt::Osmium::UI::Xaml::View::Pages::factory_implementation
{
    struct AccountPage : AccountPageT<AccountPage, implementation::AccountPage> {};
}
