#pragma once

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.Foundation.Collections;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Media;
#include "ViewModels/AccountViewModel.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct AccountViewModel : AccountViewModelT<AccountViewModel>
    {
        using Entry = winrt::Osmium::ViewModels::ListEntry;
        using Entries = Windows::Foundation::Collections::IObservableVector<Entry>;
        using HistoryEntries = Windows::Foundation::Collections::IObservableVector<winrt::Osmium::ViewModels::AccountHistoryEntry>;
        using DeviceEntry = winrt::Osmium::ViewModels::RemoteDeviceEntry;
        using DeviceEntries = Windows::Foundation::Collections::IObservableVector<DeviceEntry>;

        AccountViewModel() = default;
        bool AgreementTermsChecked() const noexcept { return m_agreementTermsChecked; }
        void AgreementTermsChecked(bool value);
        bool AgreementPrivacyChecked() const noexcept { return m_agreementPrivacyChecked; }
        void AgreementPrivacyChecked(bool value);
        bool AgreementsReady() const noexcept { return m_agreementState == AgreementLoadState::Ready; }
        bool CanStartAuthentication() const noexcept
        {
            return AgreementsReady() && m_agreementTermsChecked && m_agreementPrivacyChecked &&
                m_authAvailability != AuthAvailability::UpdateRequired;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility AuthUnavailableVisibility() const noexcept
        {
            return m_authAvailability == AuthAvailability::Unavailable ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility AuthUpdateRequiredVisibility() const noexcept
        {
            return m_authAvailability == AuthAvailability::UpdateRequired ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        void SetAuthAvailability(AuthAvailability availability);
        ::winrt::Microsoft::UI::Xaml::Visibility AgreementLoadingVisibility() const noexcept
        {
            return m_agreementState == AgreementLoadState::Loading ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility AgreementRetryVisibility() const noexcept
        {
            return m_agreementState == AgreementLoadState::Unavailable ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        void SetAgreementState(AgreementLoadState state);
        hstring AccountSecurityStatus() const { return m_accountSecurityStatus; }
        void AccountSecurityStatus(hstring const& value);
        hstring NewAccountEmail() const { return m_newAccountEmail; }
        void NewAccountEmail(hstring const& value);
        hstring CurrentAccountPassword() const { return m_currentAccountPassword; }
        void CurrentAccountPassword(hstring const& value);
        hstring EmailChangeCode() const { return m_emailChangeCode; }
        void EmailChangeCode(hstring const& value);
        hstring PasswordConfirmEmail() const { return m_passwordConfirmEmail; }
        void PasswordConfirmEmail(hstring const& value);
        hstring PasswordSetCode() const { return m_passwordSetCode; }
        void PasswordSetCode(hstring const& value);
        hstring NewAccountPassword() const { return m_newAccountPassword; }
        void NewAccountPassword(hstring const& value);
        hstring NewAccountPasswordConfirmation() const { return m_newAccountPasswordConfirmation; }
        void NewAccountPasswordConfirmation(hstring const& value);
        bool CanConfirmAccountPassword() const noexcept
        {
            return CanSetAccountPassword() && m_newAccountPassword.size() >= 8 && m_newAccountPassword.size() <= 128 &&
                m_newAccountPassword == m_newAccountPasswordConfirmation;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility AccountPasswordMismatchVisibility() const noexcept;
        hstring RecoveryEmail() const { return m_recoveryEmail; }
        void RecoveryEmail(hstring const& value);
        hstring RecoveryEmailCode() const { return m_recoveryEmailCode; }
        void RecoveryEmailCode(hstring const& value);
        hstring RecoveryRemovalConfirmEmail() const { return m_recoveryRemovalConfirmEmail; }
        void RecoveryRemovalConfirmEmail(hstring const& value);
        hstring RecoveryRemovalCode() const { return m_recoveryRemovalCode; }
        void RecoveryRemovalCode(hstring const& value);
        hstring AccountLockCode() const { return m_accountLockCode; }
        void AccountLockCode(hstring const& value);
        hstring AccountLockEmail() const { return m_accountLockEmail; }
        void AccountLockEmail(hstring const& value);
        std::int32_t UnlockChannelIndex() const noexcept { return m_unlockChannelIndex; }
        void UnlockChannelIndex(std::int32_t value);
        ::winrt::Microsoft::UI::Xaml::Visibility AccountLockVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AccountUnlockVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility UnlockChannelVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility ProfileIncompleteVisibility() const noexcept
        {
            return m_isSignedIn && !m_accountProfileComplete ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible :
                ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        bool CanConfigureRemotePower() const noexcept { return !m_isSignedIn || m_accountProfileComplete; }
        hstring ProfileIncompleteMessage() const;
        bool CanEditAccountProfile() const noexcept { return !m_profileUpdating && !m_accountLocked && !m_accountHostControlled && m_accountProfileComplete; }
        bool CanChangeAccountAvatar() const noexcept { return CanEditAccountProfile() && !m_avatarReviewPending; }
        void SetProfileUpdating(bool updating);
        bool CanChangeAccountEmail() const noexcept { return !m_accountLocked && !m_accountHostControlled && (!m_accountHasEmail || m_accountProfileComplete); }
        bool CanSetAccountPassword() const noexcept { return !m_accountLocked && !m_accountHostControlled && m_accountHasEmail && !m_accountHasPassword; }
        bool CanManageAccountSecurity() const noexcept { return !m_accountLocked && !m_accountHostControlled; }
        bool CanManageAccountTwoFa() const noexcept { return CanManageAccountSecurity() && m_accountHasPassword; }
        bool CanChangeAccountLock() const noexcept { return !m_accountHostControlled && m_accountHasEmail; }
        bool CanManageAccountBlacklist() const noexcept { return !m_accountHostControlled; }
        hstring AccountEmailActionKey() const { return m_accountHasEmail ? L"Xaml_AccountOpenEmail" : L"Xaml_AccountLinkEmail"; }
        hstring AccountRecoveryActionKey() const { return m_accountHasRecoveryEmail ? L"Xaml_AccountOpenRecovery" : L"Xaml_AccountAddRecovery"; }
        hstring AccountTwoFaActionKey() const { return m_accountTwoFaEnabled ? L"Xaml_AccountRemoveTwoFa" : L"Xaml_AccountOpenTwoFa"; }
        ::winrt::Microsoft::UI::Xaml::Visibility AccountSetPasswordVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AccountTwoFaSetupVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AccountTwoFaRemoveVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AccountRecoveryRemoveVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AccountEmailPasswordVisibility() const noexcept;
        void SetAccountSecurityState(bool locked, bool hasEmail, bool hasPassword, bool hasRecoveryEmail, bool profileComplete, bool hostControlled, bool twoFaEnabled);
        hstring AccountEmail() const { return m_accountEmail; }
        void AccountEmail(hstring const& value);
        int32_t RecoveryChannelIndex() const { return m_recoveryChannelIndex; }
        void RecoveryChannelIndex(int32_t value);
        hstring ConfirmEmail() const { return m_confirmEmail; }
        void ConfirmEmail(hstring const& value);
        hstring RecoveryCode() const { return m_recoveryCode; }
        void RecoveryCode(hstring const& value);
        hstring NewPassword() const { return m_newPassword; }
        void NewPassword(hstring const& value);
        hstring RecoveryTokenStatus() const { return m_recoveryTokenStatus; }
        void RecoveryTokenStatus(hstring const& value);
        hstring AccountPassword() const { return m_accountPassword; }
        void AccountPassword(hstring const& value);
        hstring RegistrationPasswordConfirmation() const { return m_registrationPasswordConfirmation; }
        void RegistrationPasswordConfirmation(hstring const& value);
        bool CanCompleteRegistration() const noexcept
        {
            return !m_accountPassword.empty() && m_accountPassword == m_registrationPasswordConfirmation;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility RegistrationPasswordMismatchVisibility() const noexcept;
        hstring RegistrationUsername() const { return m_registrationUsername; }
        void RegistrationUsername(hstring const& value);
        hstring RegistrationCode() const { return m_registrationCode; }
        void RegistrationCode(hstring const& value);
        hstring LoginKey() const { return m_loginKey; }
        void LoginKey(hstring const& value);
        Microsoft::UI::Xaml::Visibility AuthModeSelectionVisibility() const noexcept { return AuthModeVisibility(AuthMode::Select); }
        Microsoft::UI::Xaml::Visibility PasswordSignInVisibility() const noexcept { return AuthModeVisibility(AuthMode::Password); }
        Microsoft::UI::Xaml::Visibility RegistrationVisibility() const noexcept { return AuthModeVisibility(AuthMode::Register); }
        Microsoft::UI::Xaml::Visibility LoginKeySignInVisibility() const noexcept { return AuthModeVisibility(AuthMode::LoginKey); }
        Microsoft::UI::Xaml::Visibility QrSignInVisibility() const noexcept { return AuthModeVisibility(AuthMode::Qr); }
        Microsoft::UI::Xaml::Visibility RecoveryVisibility() const noexcept { return AuthModeVisibility(AuthMode::Recovery); }
        Microsoft::UI::Xaml::Visibility AuthBackVisibility() const noexcept;
        void SelectAuthMode(::winrt::Windows::Foundation::IInspectable const& sender, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void AdvanceAuthStep();
        void SubmitAuth();
        void UseExistingRegistrationCode(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void RegistrationPrepared(hstring const& email, hstring const& username, bool requiresCode);
        ::winrt::Microsoft::UI::Xaml::Visibility AuthWizardVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AuthIdentityVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AuthVerificationVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AuthPasswordVisibility() const noexcept;
        double AuthStepNumber() const noexcept { return m_authMode == AuthMode::Password && m_authStep == AuthStep::Password ? 2 : static_cast<int>(m_authStep) + 1; }
        double AuthStepCount() const noexcept { return m_authMode == AuthMode::Register ? 3 : 2; }
        bool CanResendRegistrationCode() const noexcept { return m_registrationCooldown == 0; }
        hstring RegistrationCooldownText() const;
        void SetRegistrationCooldown(std::int32_t seconds);
        void RefreshAccountLocalization();
        void RegistrationCodeRejected(hstring const& email);
        hstring TwoFaCode() const { return m_twoFaCode; }
        void TwoFaCode(hstring const& value);
        Microsoft::UI::Xaml::Visibility TwoFaCodeVisibility() const { return m_twoFaCodeVisibility; }
        void TwoFaCodeVisibility(Microsoft::UI::Xaml::Visibility value);
        hstring TwoFaPassword() const { return m_twoFaPassword; }
        void TwoFaPassword(hstring const& value);
        hstring TwoFaSetupCode() const { return m_twoFaSetupCode; }
        void TwoFaSetupCode(hstring const& value);
        hstring TwoFaSetupInfo() const { return m_twoFaSetupInfo; }
        void TwoFaSetupInfo(hstring const& value);
        ::winrt::Microsoft::UI::Xaml::Media::ImageSource TwoFaQrSource() const { return m_twoFaQrSource; }
        void TwoFaQrSource(::winrt::Microsoft::UI::Xaml::Media::ImageSource const& source);
        ::winrt::Microsoft::UI::Xaml::Visibility TwoFaQrVisibility() const noexcept;
        hstring LoginKeyConfirmEmail() const { return m_loginKeyConfirmEmail; }
        void LoginKeyConfirmEmail(hstring const& value);
        hstring LoginKeyCreateCode() const { return m_loginKeyCreateCode; }
        void LoginKeyCreateCode(hstring const& value);
        hstring LoginKeyCreateName() const { return m_loginKeyCreateName; }
        void LoginKeyCreateName(hstring const& value);
        hstring NewLoginKeyValue() const { return m_newLoginKeyValue; }
        void NewLoginKeyValue(hstring const& value);
        hstring AccountStatus() const { return m_accountStatus; }
        void AccountStatus(hstring const& value);
        bool AccountStatusOpen() const noexcept { return !m_accountStatus.empty(); }
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity AccountStatusSeverity() const noexcept { return m_accountStatusSeverity; }
        void SetAccountStatus(hstring const& value, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);
        void SetLocalizedAccountStatus(hstring const& key, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);
        void SetLocalizedAccountStatusFormat(hstring const& key, hstring const& argument, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);
        bool IsSignedIn() const noexcept { return m_isSignedIn; }
        void IsSignedIn(bool value);
        hstring QrStatus() const { return m_qrStatus; }
        void QrStatus(hstring const& value);
        Microsoft::UI::Xaml::Media::ImageSource QrImageSource() const { return m_qrImageSource; }
        void QrImageSource(Microsoft::UI::Xaml::Media::ImageSource const& value);
        Microsoft::UI::Xaml::Visibility QrImageVisibility() const { return m_qrImageVisibility; }
        void QrImageVisibility(Microsoft::UI::Xaml::Visibility value);
        hstring AccountUsername() const { return m_accountUsername; }
        void SetAvatarData(hstring const& data);
        ::winrt::Microsoft::UI::Xaml::Media::ImageSource AvatarSource() const { return m_avatarSource; }
        ::winrt::Microsoft::UI::Xaml::Visibility AvatarVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility AvatarFallbackVisibility() const noexcept;
        double AvatarSize() const noexcept { return m_avatarReviewPending ? 62 : 38; }
        ::winrt::Microsoft::UI::Xaml::Visibility AvatarReviewVisibility() const noexcept;
        hstring AvatarReviewElapsed() const { return m_avatarReviewElapsed; }
        void SetAvatarReview(bool pending, hstring const& elapsed);
        void AccountUsername(hstring const& value);
        hstring BlacklistStatus() const { return m_blacklistStatus; }
        void BlacklistStatus(hstring const& value);
        hstring AccountHistoryStatus() const { return m_accountHistoryStatus; }
        void AccountHistoryStatus(hstring const& value);
        int32_t OauthProviderIndex() const { return m_oauthProviderIndex; }
        void OauthProviderIndex(int32_t value);
        void SetOAuthBindings(std::int32_t available, std::int32_t bound, bool loaded);
        ::winrt::Microsoft::UI::Xaml::Visibility OAuthGoogleBindingVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility OAuthQqBindingVisibility() const noexcept;
        ::winrt::Microsoft::UI::Xaml::Visibility OAuthWechatBindingVisibility() const noexcept;
        hstring OAuthBindingStatusKey() const;
        ::winrt::Microsoft::UI::Xaml::Visibility OAuthBindingStatusVisibility() const noexcept;
        bool CanBindOAuthProvider() const noexcept;
        bool CanUnbindOAuthProvider() const noexcept;
        Microsoft::UI::Xaml::Visibility OAuthGoogleVisibility() const { return m_oAuthGoogleVisibility; }
        void OAuthGoogleVisibility(Microsoft::UI::Xaml::Visibility value);
        Microsoft::UI::Xaml::Visibility OAuthQqVisibility() const { return m_oAuthQqVisibility; }
        void OAuthQqVisibility(Microsoft::UI::Xaml::Visibility value);
        Microsoft::UI::Xaml::Visibility OAuthWechatVisibility() const { return m_oAuthWechatVisibility; }
        void OAuthWechatVisibility(Microsoft::UI::Xaml::Visibility value);
        ::winrt::Microsoft::UI::Xaml::Visibility OAuthSectionVisibility() const noexcept
        {
            using ::winrt::Microsoft::UI::Xaml::Visibility;
            return m_oAuthGoogleVisibility == Visibility::Visible || m_oAuthQqVisibility == Visibility::Visible ||
                m_oAuthWechatVisibility == Visibility::Visible ? Visibility::Visible : Visibility::Collapsed;
        }
        Entries LoginKeys() const { return m_loginKeys; }
        Entry SelectedLoginKeys() const { return m_selectedLoginKeys; }
        void SelectedLoginKeys(Entry const& value);
        Entries Blacklist() const { return m_blacklist; }
        Entry SelectedBlacklist() const { return m_selectedBlacklist; }
        void SelectedBlacklist(Entry const& value);
        HistoryEntries LoginHistory() const { return m_loginHistory; }
        HistoryEntries RemoteHistory() const { return m_remoteHistory; }
        hstring LoginHistoryStatus() const { return m_loginHistoryStatus; }
        hstring RemoteHistoryStatus() const { return m_remoteHistoryStatus; }
        bool IsLoginHistoryLoading() const noexcept { return m_loginPaging.loading; }
        bool IsRemoteHistoryLoading() const noexcept { return m_remotePaging.loading; }
        bool CanPreviousLoginHistory() const noexcept { return !m_loginPaging.loading && m_loginPaging.previous; }
        bool CanNextLoginHistory() const noexcept { return !m_loginPaging.loading && m_loginPaging.next; }
        bool CanPreviousRemoteHistory() const noexcept { return !m_remotePaging.loading && m_remotePaging.previous; }
        bool CanNextRemoteHistory() const noexcept { return !m_remotePaging.loading && m_remotePaging.next; }
        Microsoft::UI::Xaml::Visibility LoginHistoryPagingVisibility() const noexcept
        {
            return m_loginPaging.previous || m_loginPaging.next ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        Microsoft::UI::Xaml::Visibility RemoteHistoryPagingVisibility() const noexcept
        {
            return m_remotePaging.previous || m_remotePaging.next ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        void UpdateHistoryPaging(bool remote, bool loading, bool previous, bool next, hstring const& status);
        void RequestHistoryPage(bool remote, int32_t direction);
        DeviceEntries ManagedDevices() const { return m_managedDevices; }
        DeviceEntry SelectedManagedDevice() const { return m_selectedManagedDevice; }
        void SelectedManagedDevice(DeviceEntry const& value);
        hstring ManagedDeviceCountText() const { return m_managedDeviceCountText; }
        hstring ManagedDeviceStatus() const { return m_managedDeviceStatus; }
        void ManagedDeviceStatus(hstring const& value);
        bool ManagedDeviceStatusOpen() const noexcept { return !m_managedDeviceStatus.empty(); }
        void ManagedDeviceStatusOpen(bool value);
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity ManagedDeviceStatusSeverity() const noexcept { return m_managedDeviceStatusSeverity; }
        void SetLocalizedManagedDeviceStatus(hstring const& key, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);
        int32_t ManagedDevicePageOffset() const noexcept { return m_managedDevicePageOffset; }
        bool IsManagedDevicePageLoading() const noexcept { return m_isManagedDevicePageLoading; }
        bool CanRefreshManagedDevices() const noexcept { return !m_isManagedDevicePageLoading; }
        void IsManagedDevicePageLoading(bool value);
        bool HasPreviousManagedDevicePage() const noexcept { return !m_isManagedDevicePageLoading && m_managedDevicePageOffset > 0; }
        bool HasNextManagedDevicePage() const noexcept { return !m_isManagedDevicePageLoading && m_managedDeviceNextOffset >= 0; }
        void UpdateManagedDevicePage(Windows::Foundation::Collections::IVectorView<DeviceEntry> const& entries,
                                     hstring const& countText, int32_t offset, int32_t nextOffset);
        void RequestManagedDevicePage(int32_t offset);
        void RequestPreviousManagedDevicePage();
        void RequestNextManagedDevicePage();
        void RequestRefreshManagedDevices();
        void RequestManagedDeviceAction(hstring const& action, DeviceEntry const& device);
        void RequestAction(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args)
        {
            m_actions.RequestAction(sender, args);
        }
        event_token ActionRequested(Windows::Foundation::EventHandler<Windows::Foundation::IInspectable> const& handler)
        {
            return m_actions.ActionRequested(handler);
        }
        void ActionRequested(event_token const& token) noexcept { m_actions.ActionRequested(token); }
        event_token ManagedDevicePageRequested(Windows::Foundation::EventHandler<int32_t> const& handler);
        void ManagedDevicePageRequested(event_token const& token) noexcept;
        event_token ManagedDeviceActionRequested(Windows::Foundation::TypedEventHandler<DeviceEntry, hstring> const& handler);
        void ManagedDeviceActionRequested(event_token const& token) noexcept;
        event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler) { return m_propertyChanged.add(handler); }
        void PropertyChanged(event_token const& token) noexcept { m_propertyChanged.remove(token); }
        void RequestNamedAction(hstring const& action) { m_actions.RequestNamedAction(action); }
        void ClearSecurityInputs();

    private:
        void SetManagedDeviceStatus(hstring const& value, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity severity);
        enum class AuthMode { Select, Password, Register, LoginKey, Qr, Recovery };
        enum class AuthStep { Identity, Verification, Password };
        void SetAuthStep(AuthStep step);
        AuthStep m_authStep{AuthStep::Identity};
        bool m_registrationRequiresCode{true};
        std::int32_t m_registrationCooldown{};
        Microsoft::UI::Xaml::Visibility AuthModeVisibility(AuthMode mode) const noexcept;
        void SetAuthMode(AuthMode mode);
        void NotifyAuthVisibility();
        void NotifyRegistrationPassword();
        ::winrt::fire_and_forget LoadAvatarAsync(hstring data);
        void SetAvatarSource(::winrt::Microsoft::UI::Xaml::Media::ImageSource const& source);
        AuthMode m_authMode{AuthMode::Select};
        AuthAvailability m_authAvailability{AuthAvailability::Checking};
        AgreementLoadState m_agreementState{AgreementLoadState::Unavailable};
        bool m_agreementTermsChecked{}, m_agreementPrivacyChecked{};
        hstring m_accountSecurityStatus{};
        hstring m_newAccountEmail{};
        hstring m_currentAccountPassword{};
        hstring m_emailChangeCode{};
        hstring m_passwordConfirmEmail{};
        hstring m_passwordSetCode{};
        hstring m_newAccountPassword{};
        hstring m_newAccountPasswordConfirmation{};
        hstring m_recoveryEmail{};
        hstring m_recoveryEmailCode{};
        hstring m_recoveryRemovalConfirmEmail{}, m_recoveryRemovalCode{};
        hstring m_accountLockCode{};
        hstring m_accountLockEmail{};
        std::int32_t m_unlockChannelIndex{};
        bool m_accountLocked{}, m_accountHasEmail{}, m_accountHasRecoveryEmail{};
        bool m_accountHasPassword{}, m_accountProfileComplete{}, m_accountHostControlled{};
        bool m_profileUpdating{};
        bool m_accountTwoFaEnabled{};
        hstring m_accountEmail{};
        int32_t m_recoveryChannelIndex{};
        hstring m_confirmEmail{};
        hstring m_recoveryCode{};
        hstring m_newPassword{};
        hstring m_recoveryTokenStatus{};
        hstring m_accountPassword{};
        hstring m_registrationPasswordConfirmation{};
        hstring m_registrationUsername{};
        hstring m_registrationCode{};
        hstring m_loginKey{};
        hstring m_twoFaCode{};
        Microsoft::UI::Xaml::Visibility m_twoFaCodeVisibility{Microsoft::UI::Xaml::Visibility::Collapsed};
        hstring m_twoFaPassword{};
        hstring m_twoFaSetupCode{};
        hstring m_twoFaSetupInfo{};
        ::winrt::Microsoft::UI::Xaml::Media::ImageSource m_twoFaQrSource{nullptr};
        hstring m_loginKeyConfirmEmail{};
        hstring m_loginKeyCreateCode{};
        hstring m_loginKeyCreateName{};
        hstring m_newLoginKeyValue{};
        hstring m_accountStatus{}, m_accountStatusKey{};
        std::optional<hstring> m_accountStatusArgument;
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity m_accountStatusSeverity{
            ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational};
        bool m_isSignedIn{};
        hstring m_qrStatus{};
        Microsoft::UI::Xaml::Media::ImageSource m_qrImageSource{nullptr};
        Microsoft::UI::Xaml::Visibility m_qrImageVisibility{Microsoft::UI::Xaml::Visibility::Collapsed};
        hstring m_accountUsername{};
        hstring m_avatarData{};
        ::winrt::Microsoft::UI::Xaml::Media::ImageSource m_avatarSource{nullptr};
        bool m_avatarReviewPending{};
        hstring m_avatarReviewElapsed{};
        hstring m_blacklistStatus{};
        hstring m_accountHistoryStatus{};
        int32_t m_oauthProviderIndex{};
        std::int32_t m_oauthAvailable{}, m_oauthBound{};
        bool m_oauthBindingsLoaded{};
        Microsoft::UI::Xaml::Visibility m_oAuthGoogleVisibility{Microsoft::UI::Xaml::Visibility::Collapsed};
        Microsoft::UI::Xaml::Visibility m_oAuthQqVisibility{Microsoft::UI::Xaml::Visibility::Collapsed};
        Microsoft::UI::Xaml::Visibility m_oAuthWechatVisibility{Microsoft::UI::Xaml::Visibility::Collapsed};
        winrt::Osmium::ViewModels::PageActionViewModel m_actions;
        Entries m_loginKeys{single_threaded_observable_vector<Entry>()};
        Entry m_selectedLoginKeys{nullptr};
        Entries m_blacklist{single_threaded_observable_vector<Entry>()};
        Entry m_selectedBlacklist{nullptr};
        HistoryEntries m_loginHistory{single_threaded_observable_vector<winrt::Osmium::ViewModels::AccountHistoryEntry>()};
        HistoryEntries m_remoteHistory{single_threaded_observable_vector<winrt::Osmium::ViewModels::AccountHistoryEntry>()};
        struct HistoryPaging { bool loading{}, previous{}, next{}; };
        HistoryPaging m_loginPaging, m_remotePaging;
        hstring m_loginHistoryStatus, m_remoteHistoryStatus;
        DeviceEntries m_managedDevices{single_threaded_observable_vector<DeviceEntry>()};
        DeviceEntry m_selectedManagedDevice{nullptr};
        hstring m_managedDeviceCountText{}, m_managedDeviceStatus{}, m_managedDeviceStatusKey{};
        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity m_managedDeviceStatusSeverity{
            ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error};
        int32_t m_managedDevicePageOffset{}, m_managedDeviceNextOffset{-1};
        bool m_isManagedDevicePageLoading{};
        event<Windows::Foundation::EventHandler<int32_t>> m_managedDevicePageRequested;
        event<Windows::Foundation::TypedEventHandler<DeviceEntry, hstring>> m_managedDeviceActionRequested;
        event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct AccountViewModel : AccountViewModelT<AccountViewModel, implementation::AccountViewModel> {};
}
