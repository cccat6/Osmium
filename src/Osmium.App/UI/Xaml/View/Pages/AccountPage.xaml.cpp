#include "XamlWorkaround.h"
#include "UI/Xaml/Control/TogglePasswordBox.xaml.h"
#include "UI/Xaml/View/Pages/AccountPage.xaml.h"
#include "Generated Files/UI/Xaml/View/Pages/AccountPage.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Pages/AccountPage.g.cpp")
#include "UI/Xaml/View/Pages/AccountPage.g.cpp"
#endif

import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Windows.UI.ViewManagement;

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    using Microsoft::UI::Xaml::Visibility;
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;

    AccountPage::AccountPage()
    {
        InitializeComponent();
        AccountNavigation().SelectedItem(AccountNavigation().MenuItems().GetAt(0));
        m_accountStatusToolTip.Enable(accountStatus_());
        m_authChanged = m_viewModel.PropertyChanged(::winrt::auto_revoke,
            {get_weak(), &AccountPage::AuthViewModel_PropertyChanged});
    }

    void AccountPage::AuthViewModel_PropertyChanged(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
    {
        if (args.PropertyName() == L"AuthStepNumber") PresentAuthStep();
    }

    void AccountPage::PresentAuthStep()
    {
        using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;
        using ::winrt::Microsoft::UI::Xaml::Media::TranslateTransform;
        const double step = m_viewModel.AuthStepNumber();
        if (m_viewModel.AuthWizardVisibility() == Visibility::Collapsed)
        {
            m_lastAuthStep = 0;
            return;
        }
        if (step == m_lastAuthStep) return;
        const bool forward = step > m_lastAuthStep;
        m_lastAuthStep = step;
        if (!IsLoaded()) return;

        const StackPanel panel = step == 1 ? AuthIdentityPanel() :
            m_viewModel.AuthPasswordVisibility() == Visibility::Visible ? AuthPasswordPanel() : AuthVerificationPanel();
        try
        {
            if (m_authAnimation) m_authAnimation.Stop();
            if (::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled())
            {
                m_authAnimation = Resources().Lookup(box_value(L"AuthStepEntrance")).as<Storyboard>();
                const Timeline slide = m_authAnimation.Children().GetAt(0);
                const Timeline fade = m_authAnimation.Children().GetAt(1);
                slide.as<DoubleAnimation>().From(box_value(forward ? 48.0 : -48.0)
                    .as<::winrt::Windows::Foundation::IReference<double>>());
                Storyboard::SetTarget(slide, panel.RenderTransform().as<TranslateTransform>());
                Storyboard::SetTarget(fade, panel);
                m_authAnimation.Begin();
            }
        }
        catch (::winrt::hresult_error const& error)
        {
            OutputDebugStringW((L"Account step animation failed: " + std::wstring(error.message()) + L"\r\n").c_str());
        }

        DispatcherQueue().TryEnqueue([weak = get_weak(), step]
        {
            if (const ::winrt::com_ptr<AccountPage> page = weak.get(); page && page->IsLoaded() &&
                page->m_viewModel.AuthWizardVisibility() == Visibility::Visible && page->m_viewModel.AuthStepNumber() == step)
            {
                if (page->m_viewModel.AuthIdentityVisibility() == Visibility::Visible)
                    page->AuthEmailInput().Focus(FocusState::Programmatic);
                else if (page->m_viewModel.AuthVerificationVisibility() == Visibility::Visible)
                    page->AuthOtpInput().Focus(FocusState::Programmatic);
                else if (page->m_viewModel.AuthPasswordVisibility() == Visibility::Visible)
                    page->AuthPasswordInput().FocusPassword(FocusState::Programmatic);
            }
        });
    }

    Visibility AccountPage::AccountVisibility(bool signedIn) const noexcept
    {
        return signedIn ? Visibility::Visible : Visibility::Collapsed;
    }

    Visibility AccountPage::SignInVisibility(bool signedIn) const noexcept
    {
        return AccountVisibility(!signedIn);
    }

    void AccountPage::AccountNavigation_SelectionChanged(NavigationView const&, NavigationViewSelectionChangedEventArgs const& args)
    {
        const auto item = args.SelectedItem().try_as<NavigationViewItem>();
        if (!item) return;
        const auto tag = unbox_value<hstring>(item.Tag());
        ProfilePanel().Visibility(AccountVisibility(tag == L"Profile"));
        DevicesPanel().Visibility(AccountVisibility(tag == L"Devices"));
        HistoryPanel().Visibility(AccountVisibility(tag == L"History"));
        RemoteHistoryPanel().Visibility(AccountVisibility(tag == L"RemoteHistory"));
        AccountScroll().ChangeView(nullptr, box_value(0.0).as<winrt::Windows::Foundation::IReference<double>>(), nullptr, true);
        if (tag == L"Devices") m_viewModel.RequestRefreshManagedDevices();
        if (tag == L"History" || tag == L"RemoteHistory")
            m_viewModel.RequestHistoryPage(tag == L"RemoteHistory", 0);
    }

    void AccountPage::ManagedDeviceAction_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        const auto button = sender.try_as<Button>();
        const auto device = button ? button.DataContext().try_as<winrt::Osmium::ViewModels::RemoteDeviceEntry>() : nullptr;
        if (button && device && button.Tag())
            m_viewModel.RequestManagedDeviceAction(unbox_value<hstring>(button.Tag()), device);
    }

    void AccountPage::ManagedDevicePageAction_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        const auto button = sender.try_as<Button>();
        if (!button || !button.Tag()) return;
        const auto action = unbox_value<hstring>(button.Tag());
        if (action == L"Refresh") m_viewModel.RequestRefreshManagedDevices();
        else if (action == L"Previous") m_viewModel.RequestPreviousManagedDevicePage();
        else if (action == L"Next") m_viewModel.RequestNextManagedDevicePage();
    }
}
