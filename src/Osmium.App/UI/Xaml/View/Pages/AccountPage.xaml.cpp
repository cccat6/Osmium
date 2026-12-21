#include "XamlWorkaround.h"
#include <wil/resource.h>
#include "UI/Xaml/Control/TogglePasswordBox.xaml.h"
#include "UI/Xaml/View/Pages/AccountPage.xaml.h"
#include "Generated Files/UI/Xaml/View/Pages/AccountPage.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Pages/AccountPage.g.cpp")
#include "UI/Xaml/View/Pages/AccountPage.g.cpp"
#endif

import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Windows.System;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Windows.UI.ViewManagement;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    using Microsoft::UI::Xaml::Visibility;
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;

    void AccountPage::InitializeComponent()
    {
        AccountPageT::InitializeComponent();
        AccountNavigation().SelectedItem(AccountNavigation().MenuItems().GetAt(0));
        m_authChanged = m_viewModel.PropertyChanged(::winrt::auto_revoke,
            {get_weak(), &AccountPage::AuthViewModel_PropertyChanged});
    }

    void AccountPage::AuthInput_KeyDown(::winrt::Windows::Foundation::IInspectable const& sender,
        ::winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args)
    {
        if (args.Key() != ::winrt::Windows::System::VirtualKey::Enter) return;
        const FrameworkElement input = sender.as<FrameworkElement>();
        const hstring action = unbox_value<hstring>(input.Tag());
        args.Handled(true);
        if (action == L"Advance") m_viewModel.AdvanceAuthStep();
        else if (action == L"Submit" && (m_viewModel.PasswordSignInVisibility() == Visibility::Visible || m_viewModel.CanCompleteRegistration()))
            m_viewModel.SubmitAuth();
    }

    void AccountPage::AuthAdvance_Click(::winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_viewModel.AdvanceAuthStep();
    }

    void AccountPage::AuthSubmit_Click(::winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_viewModel.SubmitAuth();
    }

    void AccountPage::AccountStatus_Closing(::winrt::Microsoft::UI::Xaml::Controls::InfoBar const&,
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarClosingEventArgs const& args)
    {
        if (args.Reason() == ::winrt::Microsoft::UI::Xaml::Controls::InfoBarCloseReason::CloseButton)
            m_viewModel.AccountStatus(L"");
    }

    void AccountPage::AgreementLink_Click(::winrt::Windows::Foundation::IInspectable const& sender,
        ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        const HyperlinkButton link = sender.as<HyperlinkButton>();
        m_viewModel.RequestNamedAction(::winrt::unbox_value<::winrt::hstring>(link.Tag()));
    }

    void AccountPage::AuthViewModel_PropertyChanged(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
    {
        const hstring name = args.PropertyName();
        if (name == L"AuthStepNumber") PresentAuthStep();
        else if (name == L"IsSignedIn" && m_viewModel.IsSignedIn())
        {
            const NavigationViewItem item = AccountNavigation().SelectedItem().try_as<NavigationViewItem>();
            if (item && item.Tag()) ApplyAccountTab(unbox_value_or<hstring>(item.Tag(), L"Profile"));
        }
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

    void AccountPage::SignOut_Click(IInspectable const&, RoutedEventArgs const&)
    {
        ShowSignOutDialog();
    }

    ::winrt::fire_and_forget AccountPage::ShowSignOutDialog()
    {
        [[maybe_unused]] const ::winrt::com_ptr<AccountPage> lifetime = get_strong();
        if (m_securityDialogOpen || !XamlRoot() || !m_viewModel.IsSignedIn()) co_return;
        m_securityDialogOpen = true;
        const auto reset = wil::scope_exit([this] { m_securityDialogOpen = false; });
        try
        {
            const ::winrt::Microsoft::UI::Xaml::XamlRoot root = XamlRoot();
            CheckBox revokeAll;
            revokeAll.Content(::winrt::box_value(::winrt::hstring{
                ::Osmium::Core::LocalizationService::GetString(L"Acc_LogoutRevokeAllCheck")}));
            revokeAll.IsChecked(false);

            ContentDialog dialog;
            dialog.XamlRoot(root);
            dialog.RequestedTheme(ActualTheme());
            const ::winrt::hstring title{::Osmium::Core::LocalizationService::GetString(L"Acc_LogoutBtn")};
            dialog.Title(::winrt::box_value(title));
            dialog.PrimaryButtonText(title);
            dialog.CloseButtonText(::winrt::hstring{::Osmium::Core::LocalizationService::GetString(L"Dialog_Cancel")});
            dialog.DefaultButton(ContentDialogButton::Primary);
            dialog.Content(revokeAll);
            if (co_await dialog.ShowAsync() == ContentDialogResult::Primary &&
                XamlRoot() == root && m_viewModel.IsSignedIn())
            {
                const ::winrt::Windows::Foundation::IReference<bool> checked = revokeAll.IsChecked();
                m_viewModel.RequestNamedAction(checked && checked.Value() ? L"SignOutAll" : L"SignOut");
            }
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception&) { OutputDebugStringW(L"Sign-out dialog failed.\r\n"); }
    }

    void AccountPage::OpenSecurityDialog_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        const Button button = sender.try_as<Button>();
        if (button && button.Tag()) ShowSecurityDialog(unbox_value<hstring>(button.Tag()));
    }

    ::winrt::fire_and_forget AccountPage::ShowSecurityDialog(hstring kind)
    {
        [[maybe_unused]] const ::winrt::com_ptr<AccountPage> lifetime = get_strong();
        if (m_securityDialogOpen || !XamlRoot()) co_return;

        struct DialogDefinition { std::wstring_view kind, content, title; };
        static constexpr std::array definitions{
            DialogDefinition{L"Email", L"AccountEmailDialog", L"Acc_RowEmail"},
            DialogDefinition{L"Password", L"AccountPasswordDialog", L"Acc_RowSetPassword"},
            DialogDefinition{L"Recovery", L"AccountRecoveryDialog", L"Acc_RowRecoveryEmail"},
            DialogDefinition{L"RemoveRecovery", L"AccountRecoveryRemoveDialog", L"Acc_RecoveryEmailRemoveTitle"},
            DialogDefinition{L"Lock", L"AccountLockDialog", L"Acc_RowAccountLock"},
            DialogDefinition{L"TwoFa", L"AccountTwoFaDialog", L"Acc_RowTwoFa"},
            DialogDefinition{L"Keys", L"AccountKeysDialog", L"Acc_RowLoginKeys"},
            DialogDefinition{L"Blacklist", L"AccountBlacklistDialog", L"Acc_RowBlacklist"},
            DialogDefinition{L"OAuth", L"AccountOAuthDialog", L"Acc_OAuthBindingsHeader"}};
        const DialogDefinition* definition = nullptr;
        for (const DialogDefinition& entry : definitions)
            if (entry.kind == std::wstring_view(kind)) { definition = &entry; break; }
        if (!definition) co_return;

        m_securityDialogOpen = true;
        const auto resetDialog = wil::scope_exit([this] { m_securityDialogOpen = false; m_viewModel.ClearSecurityInputs(); });
        try
        {
            m_viewModel.AccountSecurityStatus(L"");
            if (kind == L"Keys") m_viewModel.RequestNamedAction(L"RefreshLoginKeys");
            else if (kind == L"Blacklist") m_viewModel.RequestNamedAction(L"RefreshBlacklist");
            else if (kind == L"OAuth") m_viewModel.RequestNamedAction(L"RefreshOAuthBindings");
            else if (kind == L"Lock" || kind == L"TwoFa") m_viewModel.RequestNamedAction(L"RefreshNativeAccountStatus");

            ContentDialog dialog;
            dialog.XamlRoot(XamlRoot());
            dialog.RequestedTheme(ActualTheme());
            dialog.Title(box_value(hstring{::Osmium::Core::LocalizationService::GetString(definition->title)}));
            dialog.CloseButtonText(hstring{::Osmium::Core::LocalizationService::GetString(L"Dialog_Close")});
            dialog.DefaultButton(ContentDialogButton::Close);
            dialog.Content(m_viewModel);
            dialog.ContentTemplate(Resources().Lookup(box_value(hstring{definition->content})).as<DataTemplate>());
            co_await dialog.ShowAsync();
        }
        catch (::winrt::hresult_error const& error)
        {
            OutputDebugStringW((L"Account security dialog failed: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
        catch (std::exception const& error)
        {
            OutputDebugStringA((std::string("Account security dialog failed: ") + error.what() + "\r\n").c_str());
        }
        if (kind == L"TwoFa") m_viewModel.RequestNamedAction(L"CancelTwoFaSetup");
    }

    Visibility AccountPage::AccountVisibility(bool signedIn) const noexcept
    {
        return signedIn ? Visibility::Visible : Visibility::Collapsed;
    }

    Visibility AccountPage::SignInVisibility(bool signedIn) const noexcept
    {
        return AccountVisibility(!signedIn);
    }

    void AccountPage::SelectTab(hstring const& tab)
    {
        const hstring target = tab == L"Devices" || tab == L"History" || tab == L"RemoteHistory" ? tab : hstring{L"Profile"};
        for (const ::winrt::Windows::Foundation::IInspectable& entry : AccountNavigation().MenuItems())
        {
            const NavigationViewItem item = entry.try_as<NavigationViewItem>();
            if (!item || unbox_value_or<hstring>(item.Tag(), L"") != target) continue;
            if (AccountNavigation().SelectedItem() == item) ApplyAccountTab(target);
            else AccountNavigation().SelectedItem(item);
            return;
        }
    }

    void AccountPage::AccountNavigation_SelectionChanged(NavigationView const&, NavigationViewSelectionChangedEventArgs const& args)
    {
        const NavigationViewItem item = args.SelectedItem().try_as<NavigationViewItem>();
        if (item && item.Tag()) ApplyAccountTab(unbox_value<hstring>(item.Tag()));
    }

    void AccountPage::ApplyAccountTab(hstring const& tag)
    {
        const int index = tag == L"Profile" ? 0 : tag == L"Devices" ? 1 : tag == L"History" ? 2 : tag == L"RemoteHistory" ? 3 : -1;
        if (index < 0) return;
        const int previous = std::exchange(m_currentTabIndex, index);
        ProfilePanel().Visibility(AccountVisibility(index == 0));
        DevicesPanel().Visibility(AccountVisibility(index == 1));
        HistoryPanel().Visibility(AccountVisibility(index == 2));
        RemoteHistoryPanel().Visibility(AccountVisibility(index == 3));

        try
        {
            using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;
            if (m_tabAnimation) m_tabAnimation.Stop();
            const ::winrt::Microsoft::UI::Xaml::Media::TranslateTransform transform =
                AccountTabViewport().RenderTransform().as<::winrt::Microsoft::UI::Xaml::Media::TranslateTransform>();
            transform.X(0);
            if (previous >= 0 && previous != index && IsLoaded() && m_viewModel.IsSignedIn() &&
                ::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled())
            {
                m_tabAnimation = Resources().Lookup(box_value(L"AccountTabEntrance")).as<Storyboard>();
                const Timeline slide = m_tabAnimation.Children().GetAt(0);
                const Timeline fade = m_tabAnimation.Children().GetAt(1);
                slide.as<DoubleAnimation>().From(box_value(index > previous ? 36.0 : -36.0)
                    .as<::winrt::Windows::Foundation::IReference<double>>());
                Storyboard::SetTarget(slide, transform);
                Storyboard::SetTarget(fade, AccountTabViewport());
                m_tabAnimation.Begin();
            }
        }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
        }

        AccountScroll().ChangeView(nullptr, box_value(0.0).as<::winrt::Windows::Foundation::IReference<double>>(), nullptr, true);
        if (!m_viewModel.IsSignedIn()) return;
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
