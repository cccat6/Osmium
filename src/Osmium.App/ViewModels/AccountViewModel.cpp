#include "XamlWorkaround.h"
#include "ViewModels/AccountViewModel.h"
#if __has_include("ViewModels/AccountViewModel.g.cpp")
#include "ViewModels/AccountViewModel.g.cpp"
#endif

import std;
import Osmium.UI.Xaml.Services.ImageDataService;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::ViewModels::implementation
{
    void AccountViewModel::SetAuthAvailability(AuthAvailability availability)
    {
        if (m_authAvailability == availability) return;
        m_authAvailability = availability;
        for (wchar_t const* name : {L"AuthUnavailableVisibility", L"AuthUpdateRequiredVisibility", L"CanStartAuthentication"})
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
    }

    void AccountViewModel::SetAgreementState(AgreementLoadState state)
    {
        if (m_agreementState == state) return;
        m_agreementState = state;
        m_agreementTermsChecked = m_agreementPrivacyChecked = false;
        for (wchar_t const* name : {L"AgreementTermsChecked", L"AgreementPrivacyChecked", L"AgreementsReady",
            L"AgreementLoadingVisibility", L"AgreementRetryVisibility", L"CanStartAuthentication"})
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
    }

    void AccountViewModel::AgreementTermsChecked(bool value)
    {
        if (m_agreementTermsChecked == value) return;
        m_agreementTermsChecked = value;
        m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AgreementTermsChecked"});
        m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanStartAuthentication"});
        m_actions.RequestNamedAction(L"AgreementConsentChanged");
    }

    void AccountViewModel::AgreementPrivacyChecked(bool value)
    {
        if (m_agreementPrivacyChecked == value) return;
        m_agreementPrivacyChecked = value;
        m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AgreementPrivacyChecked"});
        m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanStartAuthentication"});
        m_actions.RequestNamedAction(L"AgreementConsentChanged");
    }

    void AccountViewModel::AccountSecurityStatus(hstring const& value)
    {
        if (m_accountSecurityStatus == value) return;
        m_accountSecurityStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountSecurityStatus"});
    }

    void AccountViewModel::NewAccountEmail(hstring const& value)
    {
        if (m_newAccountEmail == value) return;
        m_newAccountEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"NewAccountEmail"});
    }

    void AccountViewModel::CurrentAccountPassword(hstring const& value)
    {
        if (m_currentAccountPassword == value) return;
        m_currentAccountPassword = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CurrentAccountPassword"});
    }

    void AccountViewModel::EmailChangeCode(hstring const& value)
    {
        if (m_emailChangeCode == value) return;
        m_emailChangeCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"EmailChangeCode"});
    }

    void AccountViewModel::PasswordConfirmEmail(hstring const& value)
    {
        if (m_passwordConfirmEmail == value) return;
        m_passwordConfirmEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"PasswordConfirmEmail"});
    }

    void AccountViewModel::PasswordSetCode(hstring const& value)
    {
        if (m_passwordSetCode == value) return;
        m_passwordSetCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"PasswordSetCode"});
    }

    void AccountViewModel::NewAccountPassword(hstring const& value)
    {
        if (m_newAccountPassword == value) return;
        m_newAccountPassword = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"NewAccountPassword"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanConfirmAccountPassword"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountPasswordMismatchVisibility"});
    }

    void AccountViewModel::RecoveryEmail(hstring const& value)
    {
        if (m_recoveryEmail == value) return;
        m_recoveryEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RecoveryEmail"});
    }

    void AccountViewModel::RecoveryEmailCode(hstring const& value)
    {
        if (m_recoveryEmailCode == value) return;
        m_recoveryEmailCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RecoveryEmailCode"});
    }

    void AccountViewModel::ClearSecurityInputs()
    {
        CurrentAccountPassword(L"");
        NewAccountPassword(L"");
        NewAccountPasswordConfirmation(L"");
        NewAccountEmail(L"");
        EmailChangeCode(L"");
        PasswordConfirmEmail(L"");
        PasswordSetCode(L"");
        RecoveryEmail(L"");
        RecoveryEmailCode(L"");
        RecoveryRemovalConfirmEmail(L"");
        RecoveryRemovalCode(L"");
        AccountLockEmail(L"");
        AccountLockCode(L"");
        UnlockChannelIndex(0);
        TwoFaPassword(L"");
        TwoFaSetupCode(L"");
        TwoFaSetupInfo(L"");
        TwoFaQrSource(nullptr);
        LoginKeyConfirmEmail(L"");
        LoginKeyCreateCode(L"");
        LoginKeyCreateName(L"");
        NewLoginKeyValue(L"");
    }

    void AccountViewModel::RecoveryRemovalConfirmEmail(hstring const& value)
    {
        if (m_recoveryRemovalConfirmEmail == value) return;
        m_recoveryRemovalConfirmEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RecoveryRemovalConfirmEmail"});
    }

    void AccountViewModel::RecoveryRemovalCode(hstring const& value)
    {
        if (m_recoveryRemovalCode == value) return;
        m_recoveryRemovalCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RecoveryRemovalCode"});
    }

    void AccountViewModel::NewAccountPasswordConfirmation(hstring const& value)
    {
        if (m_newAccountPasswordConfirmation == value) return;
        m_newAccountPasswordConfirmation = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"NewAccountPasswordConfirmation"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanConfirmAccountPassword"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountPasswordMismatchVisibility"});
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountPasswordMismatchVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return !m_newAccountPasswordConfirmation.empty() && m_newAccountPassword != m_newAccountPasswordConfirmation ?
            Visibility::Visible : Visibility::Collapsed;
    }

    void AccountViewModel::AccountLockEmail(hstring const& value)
    {
        if (m_accountLockEmail == value) return;
        m_accountLockEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountLockEmail"});
    }

    void AccountViewModel::UnlockChannelIndex(std::int32_t value)
    {
        value = m_accountHasRecoveryEmail && value == 1 ? 1 : 0;
        if (m_unlockChannelIndex == value) return;
        m_unlockChannelIndex = value;
        AccountLockEmail(L"");
        AccountLockCode(L"");
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UnlockChannelIndex"});
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountLockVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return !m_accountLocked && m_accountHasEmail ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountUnlockVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_accountLocked ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::UnlockChannelVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_accountLocked && m_accountHasRecoveryEmail ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountEmailPasswordVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_accountHasPassword ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountSetPasswordVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_accountHasPassword ? Visibility::Collapsed : Visibility::Visible;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountTwoFaSetupVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_accountTwoFaEnabled ? Visibility::Collapsed : Visibility::Visible;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountTwoFaRemoveVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_accountTwoFaEnabled ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AccountRecoveryRemoveVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_accountHasRecoveryEmail ? Visibility::Visible : Visibility::Collapsed;
    }

    void AccountViewModel::SetProfileUpdating(bool updating)
    {
        if (m_profileUpdating == updating) return;
        m_profileUpdating = updating;
        m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanEditAccountProfile"});
        m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanChangeAccountAvatar"});
    }

    hstring AccountViewModel::ProfileIncompleteMessage() const
    {
        return hstring{::Osmium::Core::LocalizationService::GetString(
            m_accountHasEmail ? L"Acc_ProfileIncompleteNoPasswordDesc" : L"Acc_ProfileIncompleteNoEmailDesc")};
    }

    void AccountViewModel::SetAccountSecurityState(bool locked, bool hasEmail, bool hasPassword, bool hasRecoveryEmail,
        bool profileComplete, bool hostControlled, bool twoFaEnabled)
    {
        if (m_accountLocked == locked && m_accountHasEmail == hasEmail && m_accountHasPassword == hasPassword &&
            m_accountHasRecoveryEmail == hasRecoveryEmail && m_accountProfileComplete == profileComplete &&
            m_accountHostControlled == hostControlled && m_accountTwoFaEnabled == twoFaEnabled) return;
        const bool changedLock = m_accountLocked != locked;
        const bool enabledTwoFa = !m_accountTwoFaEnabled && twoFaEnabled;
        m_accountLocked = locked;
        m_accountHasEmail = hasEmail;
        m_accountHasPassword = hasPassword;
        m_accountHasRecoveryEmail = hasRecoveryEmail;
        m_accountProfileComplete = profileComplete;
        m_accountHostControlled = hostControlled;
        m_accountTwoFaEnabled = twoFaEnabled;
        if (enabledTwoFa)
        {
            TwoFaQrSource(nullptr);
            TwoFaSetupInfo(L"");
            TwoFaPassword(L"");
            TwoFaSetupCode(L"");
        }
        if (changedLock || (!hasEmail && !locked))
        {
            AccountLockEmail(L"");
            AccountLockCode(L"");
            UnlockChannelIndex(0);
        }
        else if (!hasRecoveryEmail) UnlockChannelIndex(0);
        for (wchar_t const* name : {L"AccountLockVisibility", L"AccountUnlockVisibility", L"UnlockChannelVisibility",
            L"ProfileIncompleteVisibility", L"ProfileIncompleteMessage", L"CanConfigureRemotePower", L"CanEditAccountProfile", L"CanChangeAccountAvatar", L"CanChangeAccountEmail", L"CanSetAccountPassword", L"CanManageAccountSecurity",
            L"CanManageAccountTwoFa", L"CanChangeAccountLock", L"CanManageAccountBlacklist", L"CanBindOAuthProvider", L"CanUnbindOAuthProvider", L"AccountEmailActionKey",
            L"AccountRecoveryActionKey", L"AccountTwoFaActionKey", L"AccountSetPasswordVisibility",
            L"AccountTwoFaSetupVisibility", L"AccountTwoFaRemoveVisibility", L"AccountRecoveryRemoveVisibility", L"AccountEmailPasswordVisibility", L"CanConfirmAccountPassword"})
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
    }

    void AccountViewModel::AccountLockCode(hstring const& value)
    {
        if (m_accountLockCode == value) return;
        m_accountLockCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountLockCode"});
    }

    void AccountViewModel::AccountEmail(hstring const& value)
    {
        if (m_accountEmail == value) return;
        m_accountEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountEmail"});
    }

    void AccountViewModel::RecoveryChannelIndex(int32_t value)
    {
        if (m_recoveryChannelIndex == value) return;
        m_recoveryChannelIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RecoveryChannelIndex"});
    }

    void AccountViewModel::ConfirmEmail(hstring const& value)
    {
        if (m_confirmEmail == value) return;
        m_confirmEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ConfirmEmail"});
    }

    void AccountViewModel::RecoveryCode(hstring const& value)
    {
        if (m_recoveryCode == value) return;
        m_recoveryCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RecoveryCode"});
    }

    void AccountViewModel::NewPassword(hstring const& value)
    {
        if (m_newPassword == value) return;
        m_newPassword = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"NewPassword"});
    }

    void AccountViewModel::RecoveryTokenStatus(hstring const& value)
    {
        if (m_recoveryTokenStatus == value) return;
        m_recoveryTokenStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RecoveryTokenStatus"});
    }

    void AccountViewModel::AccountPassword(hstring const& value)
    {
        if (m_accountPassword == value) return;
        m_accountPassword = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountPassword"});
        NotifyRegistrationPassword();
    }

    void AccountViewModel::RegistrationPasswordConfirmation(hstring const& value)
    {
        if (m_registrationPasswordConfirmation == value) return;
        m_registrationPasswordConfirmation = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RegistrationPasswordConfirmation"});
        NotifyRegistrationPassword();
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::RegistrationPasswordMismatchVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return !m_registrationPasswordConfirmation.empty() && !CanCompleteRegistration() ? Visibility::Visible : Visibility::Collapsed;
    }

    void AccountViewModel::NotifyRegistrationPassword()
    {
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanCompleteRegistration"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RegistrationPasswordMismatchVisibility"});
    }

    void AccountViewModel::RegistrationUsername(hstring const& value)
    {
        if (m_registrationUsername == value) return;
        m_registrationUsername = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RegistrationUsername"});
    }

    void AccountViewModel::RegistrationCode(hstring const& value)
    {
        if (m_registrationCode == value) return;
        m_registrationCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RegistrationCode"});
    }

    void AccountViewModel::LoginKey(hstring const& value)
    {
        if (m_loginKey == value) return;
        m_loginKey = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"LoginKey"});
    }

    Microsoft::UI::Xaml::Visibility AccountViewModel::AuthModeVisibility(AuthMode mode) const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_authMode == mode && m_twoFaCodeVisibility == Visibility::Collapsed ? Visibility::Visible : Visibility::Collapsed;
    }

    Microsoft::UI::Xaml::Visibility AccountViewModel::AuthBackVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_authMode != AuthMode::Select && m_twoFaCodeVisibility == Visibility::Collapsed ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AuthWizardVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return (m_authMode == AuthMode::Password || m_authMode == AuthMode::Register) &&
            m_twoFaCodeVisibility == Visibility::Collapsed ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AuthIdentityVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return AuthWizardVisibility() == Visibility::Visible && m_authStep == AuthStep::Identity ?
            Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AuthVerificationVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return AuthWizardVisibility() == Visibility::Visible && m_authMode == AuthMode::Register && m_authStep == AuthStep::Verification ?
            Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AuthPasswordVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return AuthWizardVisibility() == Visibility::Visible && m_authStep == AuthStep::Password ?
            Visibility::Visible : Visibility::Collapsed;
    }

    void AccountViewModel::SetAuthStep(AuthStep step)
    {
        if (m_authStep == step) return;
        m_authStep = step;
        NotifyAuthVisibility();
    }

    void AccountViewModel::AdvanceAuthStep()
    {
        if (m_authStep == AuthStep::Identity && (m_authMode == AuthMode::Password || m_authMode == AuthMode::Register))
        {
            if (std::wstring_view(m_accountEmail).find(L'@') == std::wstring_view::npos)
            {
                SetLocalizedAccountStatus(L"Acc_ErrInvalidEmail", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
                return;
            }
            if (m_authMode == AuthMode::Password)
            {
                AccountStatus(L"");
                SetAuthStep(AuthStep::Password);
            }
            else m_actions.RequestNamedAction(L"PrepareRegistrationStep");
        }
        else if (m_authStep == AuthStep::Verification && m_authMode == AuthMode::Register)
        {
            const std::wstring_view code{m_registrationCode};
            if (code.size() != 6 || !std::ranges::all_of(code, [](wchar_t ch) { return ch >= L'0' && ch <= L'9'; }))
            {
                SetLocalizedAccountStatus(L"Acc_ErrEnterOtpFirst", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
                return;
            }
            AccountStatus(L"");
            SetAuthStep(AuthStep::Password);
        }
    }

    hstring AccountViewModel::RegistrationCooldownText() const
    {
        if (!m_registrationCooldown) return {};
        const std::array arguments{std::to_wstring(m_registrationCooldown)};
        return hstring{::Osmium::Core::LocalizationService::Format(L"Acc_OtpResendCooldownFmt", arguments)};
    }

    void AccountViewModel::SetRegistrationCooldown(std::int32_t seconds)
    {
        seconds = std::max(0, seconds);
        if (m_registrationCooldown == seconds) return;
        m_registrationCooldown = seconds;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanResendRegistrationCode"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RegistrationCooldownText"});
    }

    void AccountViewModel::RefreshAccountLocalization()
    {
        if (!m_accountStatusKey.empty())
        {
            const hstring key = m_accountStatusKey;
            const ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity = m_accountStatusSeverity;
            if (m_accountStatusArgument) SetLocalizedAccountStatusFormat(key, *m_accountStatusArgument, severity);
            else SetLocalizedAccountStatus(key, severity);
        }
        if (!m_managedDeviceStatusKey.empty())
        {
            const hstring key = m_managedDeviceStatusKey;
            const ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity = m_managedDeviceStatusSeverity;
            SetLocalizedManagedDeviceStatus(key, severity);
        }
        m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ProfileIncompleteMessage"});
        if (m_registrationCooldown)
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RegistrationCooldownText"});
    }

    void AccountViewModel::RegistrationCodeRejected(hstring const& email)
    {
        if (m_authMode != AuthMode::Register || m_authStep != AuthStep::Password || m_accountEmail != email ||
            !m_registrationRequiresCode) return;
        RegistrationCode(L"");
        SetAuthStep(AuthStep::Verification);
    }

    void AccountViewModel::SubmitAuth()
    {
        if (m_authStep != AuthStep::Password || (m_authMode != AuthMode::Password && m_authMode != AuthMode::Register)) return;
        if (m_accountPassword.size() < 8 || m_accountPassword.size() > 128)
        {
            SetLocalizedAccountStatus(L"Acc_ErrPasswordLength", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
            return;
        }
        if (m_authMode == AuthMode::Register && !CanCompleteRegistration())
        {
            SetLocalizedAccountStatus(L"Acc_ErrPasswordMismatch", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
            return;
        }
        if (m_authMode == AuthMode::Register && m_registrationRequiresCode && m_registrationCode.empty())
        {
            SetAuthStep(AuthStep::Verification);
            return;
        }
        m_actions.RequestNamedAction(m_authMode == AuthMode::Password ? L"SignIn" : L"CompleteRegistration");
    }

    void AccountViewModel::UseExistingRegistrationCode(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        if (m_authMode != AuthMode::Register || m_authStep != AuthStep::Identity) return;
        if (std::wstring_view(m_accountEmail).find(L'@') == std::wstring_view::npos)
        {
            SetLocalizedAccountStatus(L"Acc_ErrInvalidEmail", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
            return;
        }
        m_actions.RequestNamedAction(L"PrepareRegistrationWithCode");
    }

    void AccountViewModel::RegistrationPrepared(hstring const& email, hstring const& username, bool requiresCode)
    {
        if (m_authMode != AuthMode::Register || m_authStep != AuthStep::Identity || m_accountEmail != email) return;
        m_registrationRequiresCode = requiresCode;
        if (m_registrationUsername.empty()) RegistrationUsername(username);
        AccountStatus(L"");
        SetAuthStep(requiresCode ? AuthStep::Verification : AuthStep::Password);
    }

    void AccountViewModel::NotifyAuthVisibility()
    {
        for (wchar_t const* name : { L"AuthModeSelectionVisibility", L"PasswordSignInVisibility",
            L"RegistrationVisibility", L"LoginKeySignInVisibility", L"QrSignInVisibility", L"RecoveryVisibility", L"AuthBackVisibility", L"AuthWizardVisibility",
            L"AuthIdentityVisibility", L"AuthVerificationVisibility", L"AuthPasswordVisibility", L"AuthStepNumber", L"AuthStepCount" })
        {
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{ name });
        }
    }

    void AccountViewModel::SetAuthMode(AuthMode mode)
    {
        if (m_authMode == mode) return;
        m_authMode = mode;
        m_authStep = AuthStep::Identity;
        m_registrationRequiresCode = true;
        NotifyAuthVisibility();
    }

    void AccountViewModel::SelectAuthMode(::winrt::Windows::Foundation::IInspectable const& sender,
        ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        const ::winrt::Microsoft::UI::Xaml::FrameworkElement element = sender.try_as<::winrt::Microsoft::UI::Xaml::FrameworkElement>();
        if (!element || !element.Tag() || m_twoFaCodeVisibility == ::winrt::Microsoft::UI::Xaml::Visibility::Visible) return;
        const hstring tag = unbox_value_or<hstring>(element.Tag(), L"");
        if (tag == L"Select")
        {
            if (m_authStep != AuthStep::Identity)
            {
                AccountPassword(L"");
                RegistrationPasswordConfirmation(L"");
                SetAuthStep(m_authStep == AuthStep::Password && m_authMode == AuthMode::Register && m_registrationRequiresCode
                    ? AuthStep::Verification : AuthStep::Identity);
                return;
            }
            if (m_authMode == AuthMode::Qr) m_actions.RequestNamedAction(L"CancelQrLogin");
            AccountPassword(L"");
            RegistrationPasswordConfirmation(L"");
            LoginKey(L"");
            RegistrationCode(L"");
            RecoveryCode(L"");
            NewPassword(L"");
            SetAuthMode(AuthMode::Select);
        }
        else if (tag == L"Password") SetAuthMode(AuthMode::Password);
        else if (tag == L"Register") SetAuthMode(AuthMode::Register);
        else if (tag == L"LoginKey") SetAuthMode(AuthMode::LoginKey);
        else if (tag == L"Qr") SetAuthMode(AuthMode::Qr);
        else if (tag == L"Recovery") SetAuthMode(AuthMode::Recovery);
    }

    void AccountViewModel::TwoFaCode(hstring const& value)
    {
        if (m_twoFaCode == value) return;
        m_twoFaCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TwoFaCode"});
    }

    void AccountViewModel::TwoFaCodeVisibility(Microsoft::UI::Xaml::Visibility value)
    {
        if (m_twoFaCodeVisibility == value) return;
        m_twoFaCodeVisibility = value;
        NotifyAuthVisibility();
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TwoFaCodeVisibility"});
    }

    void AccountViewModel::TwoFaPassword(hstring const& value)
    {
        if (m_twoFaPassword == value) return;
        m_twoFaPassword = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TwoFaPassword"});
    }

    void AccountViewModel::TwoFaSetupCode(hstring const& value)
    {
        if (m_twoFaSetupCode == value) return;
        m_twoFaSetupCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TwoFaSetupCode"});
    }

    void AccountViewModel::TwoFaQrSource(::winrt::Microsoft::UI::Xaml::Media::ImageSource const& source)
    {
        if (m_twoFaQrSource == source) return;
        m_twoFaQrSource = source;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TwoFaQrSource"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TwoFaQrVisibility"});
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::TwoFaQrVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_twoFaQrSource ? Visibility::Visible : Visibility::Collapsed;
    }

    void AccountViewModel::TwoFaSetupInfo(hstring const& value)
    {
        if (m_twoFaSetupInfo == value) return;
        m_twoFaSetupInfo = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TwoFaSetupInfo"});
    }

    void AccountViewModel::LoginKeyConfirmEmail(hstring const& value)
    {
        if (m_loginKeyConfirmEmail == value) return;
        m_loginKeyConfirmEmail = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"LoginKeyConfirmEmail"});
    }

    void AccountViewModel::LoginKeyCreateCode(hstring const& value)
    {
        if (m_loginKeyCreateCode == value) return;
        m_loginKeyCreateCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"LoginKeyCreateCode"});
    }

    void AccountViewModel::LoginKeyCreateName(hstring const& value)
    {
        if (m_loginKeyCreateName == value) return;
        m_loginKeyCreateName = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"LoginKeyCreateName"});
    }

    void AccountViewModel::NewLoginKeyValue(hstring const& value)
    {
        if (m_newLoginKeyValue == value) return;
        m_newLoginKeyValue = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"NewLoginKeyValue"});
    }

    void AccountViewModel::AccountStatus(hstring const& value)
    {
        SetAccountStatus(value, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
    }

    void AccountViewModel::SetLocalizedAccountStatus(hstring const& key, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity)
    {
        const hstring resourceKey = key;
        SetAccountStatus(hstring{::Osmium::Core::LocalizationService::GetString(std::wstring_view(resourceKey))}, severity);
        m_accountStatusKey = resourceKey;
    }

    void AccountViewModel::SetLocalizedAccountStatusFormat(hstring const& key, hstring const& argument,
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity)
    {
        const hstring resourceKey = key;
        const hstring formatArgument = argument;
        const std::array arguments{std::wstring(formatArgument)};
        SetAccountStatus(hstring{::Osmium::Core::LocalizationService::Format(std::wstring_view(resourceKey), arguments)}, severity);
        m_accountStatusKey = resourceKey;
        m_accountStatusArgument = formatArgument;
    }

    void AccountViewModel::SetAccountStatus(hstring const& value, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity)
    {
        m_accountStatusKey = {};
        m_accountStatusArgument.reset();
        const bool textChanged = m_accountStatus != value;
        const bool severityChanged = m_accountStatusSeverity != severity;
        if (!textChanged && !severityChanged) return;
        m_accountStatus = value;
        m_accountStatusSeverity = severity;
        if (severityChanged)
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountStatusSeverity"});
        if (textChanged)
        {
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountStatus"});
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountStatusOpen"});
        }
    }

    void AccountViewModel::IsSignedIn(bool value)
    {
        if (m_isSignedIn == value) return;
        m_isSignedIn = value;
        if (value) RegistrationPasswordConfirmation(L"");
        SetAuthMode(AuthMode::Select);
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{ L"IsSignedIn" });
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ProfileIncompleteVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanConfigureRemotePower"});
    }

    void AccountViewModel::QrStatus(hstring const& value)
    {
        if (m_qrStatus == value) return;
        m_qrStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"QrStatus"});
    }

    void AccountViewModel::QrImageSource(Microsoft::UI::Xaml::Media::ImageSource const& value)
    {
        if (m_qrImageSource == value) return;
        m_qrImageSource = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"QrImageSource"});
    }

    void AccountViewModel::QrImageVisibility(Microsoft::UI::Xaml::Visibility value)
    {
        if (m_qrImageVisibility == value) return;
        m_qrImageVisibility = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"QrImageVisibility"});
    }

    void AccountViewModel::SetAvatarData(hstring const& data)
    {
        if (m_avatarData == data) return;
        m_avatarData = data;
        SetAvatarSource(nullptr);
        if (!data.empty()) LoadAvatarAsync(data);
    }

    void AccountViewModel::SetAvatarSource(::winrt::Microsoft::UI::Xaml::Media::ImageSource const& source)
    {
        if (m_avatarSource == source) return;
        m_avatarSource = source;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AvatarSource"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AvatarVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AvatarFallbackVisibility"});
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AvatarVisibility() const noexcept
    {
        return m_avatarSource ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AvatarFallbackVisibility() const noexcept
    {
        return m_avatarSource ? ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed : ::winrt::Microsoft::UI::Xaml::Visibility::Visible;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::AvatarReviewVisibility() const noexcept
    {
        return m_avatarReviewPending ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible :
            ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
    }

    void AccountViewModel::SetAvatarReview(bool pending, hstring const& elapsed)
    {
        if (m_avatarReviewPending != pending)
        {
            m_avatarReviewPending = pending;
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AvatarSize"});
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AvatarReviewVisibility"});
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanChangeAccountAvatar"});
        }
        if (m_avatarReviewElapsed != elapsed)
        {
            m_avatarReviewElapsed = elapsed;
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AvatarReviewElapsed"});
        }
    }

    ::winrt::fire_and_forget AccountViewModel::LoadAvatarAsync(hstring data)
    {
        const ::winrt::com_ptr<AccountViewModel> lifetime = get_strong();
        // The legacy avatar editor emits up to 48 KiB of compressed image data.
        if (data.size() > 128 * 1024 || !std::wstring_view(data).starts_with(L"data:image/")) co_return;
        try
        {
            const ::winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage image =
                co_await ::Osmium::UI::Xaml::Services::DecodeImageData(std::wstring(data), false);
            if (m_avatarData == data) SetAvatarSource(image);
        }
        catch (::winrt::hresult_error const& error)
        {
            OutputDebugStringW((L"Account avatar could not be decoded: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
        catch (std::exception const& error)
        {
            OutputDebugStringA((std::string("Account avatar could not be decoded: ") + error.what() + "\r\n").c_str());
        }
    }

    void AccountViewModel::AccountUsername(hstring const& value)
    {
        if (m_accountUsername == value) return;
        m_accountUsername = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountUsername"});
    }

    void AccountViewModel::BlacklistStatus(hstring const& value)
    {
        if (m_blacklistStatus == value) return;
        m_blacklistStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"BlacklistStatus"});
    }

    void AccountViewModel::RequestHistoryPage(bool remote, int32_t direction)
    {
        if (direction < -1 || direction > 1) return;
        const hstring action = remote
            ? (direction < 0 ? L"PreviousRemoteHistory" : direction > 0 ? L"NextRemoteHistory" : L"RefreshRemoteHistory")
            : (direction < 0 ? L"PreviousLoginHistory" : direction > 0 ? L"NextLoginHistory" : L"RefreshLoginHistory");
        m_actions.RequestNamedAction(action);
    }

    void AccountViewModel::UpdateHistoryPaging(bool remote, bool loading, bool previous, bool next, hstring const& status)
    {
        HistoryPaging& paging = remote ? m_remotePaging : m_loginPaging;
        hstring& currentStatus = remote ? m_remoteHistoryStatus : m_loginHistoryStatus;
        const bool loadingChanged = paging.loading != loading;
        const bool visibilityChanged = (paging.previous || paging.next) != (previous || next);
        const bool previousChanged = (!paging.loading && paging.previous) != (!loading && previous);
        const bool nextChanged = (!paging.loading && paging.next) != (!loading && next);
        paging = {loading, previous, next};
        const auto notify = [this](wchar_t const* name)
        {
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
        };
        if (loadingChanged) notify(remote ? L"IsRemoteHistoryLoading" : L"IsLoginHistoryLoading");
        if (previousChanged) notify(remote ? L"CanPreviousRemoteHistory" : L"CanPreviousLoginHistory");
        if (nextChanged) notify(remote ? L"CanNextRemoteHistory" : L"CanNextLoginHistory");
        if (visibilityChanged) notify(remote ? L"RemoteHistoryPagingVisibility" : L"LoginHistoryPagingVisibility");
        if (currentStatus != status)
        {
            currentStatus = status;
            notify(remote ? L"RemoteHistoryStatus" : L"LoginHistoryStatus");
        }
    }

    void AccountViewModel::AccountHistoryStatus(hstring const& value)
    {
        if (m_accountHistoryStatus == value) return;
        m_accountHistoryStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccountHistoryStatus"});
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::OAuthGoogleBindingVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return ((m_oauthAvailable | m_oauthBound) & 1) ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::OAuthQqBindingVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return ((m_oauthAvailable | m_oauthBound) & 2) ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::OAuthWechatBindingVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return ((m_oauthAvailable | m_oauthBound) & 4) ? Visibility::Visible : Visibility::Collapsed;
    }

    hstring AccountViewModel::OAuthBindingStatusKey() const
    {
        if (m_oauthProviderIndex < 0 || m_oauthProviderIndex > 2) return {};
        return (m_oauthBound & (1 << m_oauthProviderIndex)) ? L"Xaml_AccountOAuthBound" : L"Xaml_AccountOAuthUnbound";
    }

    ::winrt::Microsoft::UI::Xaml::Visibility AccountViewModel::OAuthBindingStatusVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_oauthBindingsLoaded && m_oauthProviderIndex >= 0 ? Visibility::Visible : Visibility::Collapsed;
    }

    bool AccountViewModel::CanBindOAuthProvider() const noexcept
    {
        if (!CanManageAccountSecurity() || !m_oauthBindingsLoaded || m_oauthProviderIndex < 0 || m_oauthProviderIndex > 2) return false;
        const int provider = 1 << m_oauthProviderIndex;
        return (m_oauthAvailable & provider) && !(m_oauthBound & provider);
    }

    bool AccountViewModel::CanUnbindOAuthProvider() const noexcept
    {
        return CanManageAccountSecurity() && m_oauthBindingsLoaded && m_oauthProviderIndex >= 0 &&
            m_oauthProviderIndex <= 2 && (m_oauthBound & (1 << m_oauthProviderIndex));
    }

    void AccountViewModel::SetOAuthBindings(std::int32_t available, std::int32_t bound, bool loaded)
    {
        if (m_oauthAvailable == available && m_oauthBound == bound && m_oauthBindingsLoaded == loaded) return;
        m_oauthAvailable = available & 7;
        m_oauthBound = bound & 7;
        m_oauthBindingsLoaded = loaded;
        const int providers = m_oauthAvailable | m_oauthBound;
        if (m_oauthProviderIndex < 0 || m_oauthProviderIndex > 2 || !(providers & (1 << m_oauthProviderIndex)))
            OauthProviderIndex(providers & 1 ? 0 : providers & 2 ? 1 : providers & 4 ? 2 : -1);
        for (wchar_t const* name : {L"OAuthGoogleBindingVisibility", L"OAuthQqBindingVisibility", L"OAuthWechatBindingVisibility",
            L"OAuthBindingStatusKey", L"OAuthBindingStatusVisibility", L"CanBindOAuthProvider", L"CanUnbindOAuthProvider"})
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
    }

    void AccountViewModel::OauthProviderIndex(int32_t value)
    {
        if (m_oauthProviderIndex == value) return;
        m_oauthProviderIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OauthProviderIndex"});
        for (wchar_t const* name : {L"OAuthBindingStatusKey", L"OAuthBindingStatusVisibility", L"CanBindOAuthProvider", L"CanUnbindOAuthProvider"})
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
    }

    void AccountViewModel::OAuthGoogleVisibility(Microsoft::UI::Xaml::Visibility value)
    {
        if (m_oAuthGoogleVisibility == value) return;
        m_oAuthGoogleVisibility = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OAuthGoogleVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OAuthSectionVisibility"});
    }

    void AccountViewModel::OAuthQqVisibility(Microsoft::UI::Xaml::Visibility value)
    {
        if (m_oAuthQqVisibility == value) return;
        m_oAuthQqVisibility = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OAuthQqVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OAuthSectionVisibility"});
    }

    void AccountViewModel::OAuthWechatVisibility(Microsoft::UI::Xaml::Visibility value)
    {
        if (m_oAuthWechatVisibility == value) return;
        m_oAuthWechatVisibility = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OAuthWechatVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OAuthSectionVisibility"});
    }

    void AccountViewModel::SelectedLoginKeys(Entry const& value)
    {
        if (m_selectedLoginKeys == value) return;
        m_selectedLoginKeys = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SelectedLoginKeys"});
    }

    void AccountViewModel::SelectedBlacklist(Entry const& value)
    {
        if (m_selectedBlacklist == value) return;
        m_selectedBlacklist = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SelectedBlacklist"});
    }

    void AccountViewModel::SelectedManagedDevice(DeviceEntry const& value)
    {
        if (m_selectedManagedDevice == value) return;
        m_selectedManagedDevice = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SelectedManagedDevice"});
    }

    void AccountViewModel::ManagedDeviceStatus(hstring const& value)
    {
        SetManagedDeviceStatus(value, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
    }

    void AccountViewModel::ManagedDeviceStatusOpen(bool value)
    {
        if (!value) ManagedDeviceStatus(L"");
    }

    void AccountViewModel::SetLocalizedManagedDeviceStatus(hstring const& key,
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity)
    {
        const hstring resourceKey = key;
        SetManagedDeviceStatus(hstring{::Osmium::Core::LocalizationService::GetString(std::wstring_view(resourceKey))}, severity);
        m_managedDeviceStatusKey = resourceKey;
    }

    void AccountViewModel::SetManagedDeviceStatus(hstring const& value,
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity)
    {
        m_managedDeviceStatusKey = {};
        const bool severityChanged = m_managedDeviceStatusSeverity != severity;
        const bool textChanged = m_managedDeviceStatus != value;
        m_managedDeviceStatusSeverity = severity;
        m_managedDeviceStatus = value;
        if (severityChanged)
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ManagedDeviceStatusSeverity"});
        if (textChanged)
        {
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ManagedDeviceStatus"});
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ManagedDeviceStatusOpen"});
        }
    }

    void AccountViewModel::IsManagedDevicePageLoading(bool value)
    {
        if (m_isManagedDevicePageLoading == value) return;
        m_isManagedDevicePageLoading = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"IsManagedDevicePageLoading"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanRefreshManagedDevices"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HasPreviousManagedDevicePage"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HasNextManagedDevicePage"});
    }

    void AccountViewModel::UpdateManagedDevicePage(
        Windows::Foundation::Collections::IVectorView<DeviceEntry> const& entries,
        hstring const& countText, int32_t offset, int32_t nextOffset)
    {
        std::vector<DeviceEntry> page;
        page.reserve(entries.Size());
        for (auto const& entry : entries) page.push_back(entry);
        m_managedDevices.ReplaceAll(page);
        SelectedManagedDevice(nullptr);
        if (m_managedDeviceCountText != countText)
        {
            m_managedDeviceCountText = countText;
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ManagedDeviceCountText"});
        }
        if (m_managedDevicePageOffset != offset)
        {
            m_managedDevicePageOffset = offset;
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ManagedDevicePageOffset"});
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HasPreviousManagedDevicePage"});
        }
        if (m_managedDeviceNextOffset != nextOffset)
        {
            m_managedDeviceNextOffset = nextOffset;
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HasNextManagedDevicePage"});
        }
    }

    void AccountViewModel::RequestManagedDevicePage(int32_t offset)
    {
        if (offset < 0 || m_isManagedDevicePageLoading) return;
        m_managedDevicePageRequested(*this, offset);
    }

    void AccountViewModel::RequestPreviousManagedDevicePage()
    {
        if (!HasPreviousManagedDevicePage()) return;
        RequestManagedDevicePage(std::max(0, m_managedDevicePageOffset - 100));
    }

    void AccountViewModel::RequestNextManagedDevicePage()
    {
        if (HasNextManagedDevicePage()) RequestManagedDevicePage(m_managedDeviceNextOffset);
    }

    void AccountViewModel::RequestRefreshManagedDevices()
    {
        RequestManagedDevicePage(0);
    }

    void AccountViewModel::RequestManagedDeviceAction(hstring const& action, DeviceEntry const& device)
    {
        if (!device) return;
        SelectedManagedDevice(device);
        m_managedDeviceActionRequested(device, action);
    }

    event_token AccountViewModel::ManagedDevicePageRequested(Windows::Foundation::EventHandler<int32_t> const& handler)
    {
        return m_managedDevicePageRequested.add(handler);
    }

    void AccountViewModel::ManagedDevicePageRequested(event_token const& token) noexcept
    {
        m_managedDevicePageRequested.remove(token);
    }

    event_token AccountViewModel::ManagedDeviceActionRequested(
        Windows::Foundation::TypedEventHandler<DeviceEntry, hstring> const& handler)
    {
        return m_managedDeviceActionRequested.add(handler);
    }

    void AccountViewModel::ManagedDeviceActionRequested(event_token const& token) noexcept
    {
        m_managedDeviceActionRequested.remove(token);
    }
}
