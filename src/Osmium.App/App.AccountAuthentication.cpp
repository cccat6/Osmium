module;

#include "XamlWorkaround.h"
#include <wil/resource.h>

module Osmium.App;

import std;
import winrt_base;
import winrt.Windows.Data.Json;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Windows.Foundation;
import winrt.Windows.System;
import winrt.Osmium.ViewModels;
import winrt.Osmium.UI.Xaml.View.Windows;
import Osmium.Core.AccountModels;
import Osmium.Core.AccountService;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::implementation
{
    using ::Osmium::Core::LocalizationService;
    winrt::fire_and_forget App::RefreshOAuthProviders()
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        using ::winrt::Osmium::ViewModels::AuthAvailability;
        if (m_exiting || !m_account || m_oauthLookupPending) co_return;
        m_oauthLookupPending = true;
        m_accountViewModel.SetAuthAvailability(AuthAvailability::Checking);
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        m_accountViewModel.OAuthGoogleVisibility(Visibility::Collapsed);
        m_accountViewModel.OAuthQqVisibility(Visibility::Collapsed);
        m_accountViewModel.OAuthWechatVisibility(Visibility::Collapsed);

        const ::winrt::apartment_context uiThread;
        AuthAvailability availability = AuthAvailability::Unavailable;
        std::array<bool, 3> providers{};
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            const ::Osmium::Core::AccountApiResult result = m_account->GetOAuthProviders();
            if (result.code == ::Osmium::Core::OsmiumErrorCode::VersionUnsupported)
                availability = AuthAvailability::UpdateRequired;
            else if (result.ok && result.data && result.data.ValueType() == ::winrt::Windows::Data::Json::JsonValueType::Object)
            {
                const ::winrt::Windows::Data::Json::JsonObject data = result.data.GetObject();
                constexpr std::array<std::wstring_view, 3> names{L"google", L"qq", L"wechat"};
                for (std::size_t i = 0; i < names.size(); ++i)
                {
                    const ::winrt::hstring name{names[i]};
                    providers[i] = data.HasKey(name) &&
                        data.GetNamedValue(name).ValueType() == ::winrt::Windows::Data::Json::JsonValueType::Boolean &&
                        data.GetNamedBoolean(name);
                }
                availability = AuthAvailability::Available;
            }
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn(::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        try { co_await uiThread; }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            co_return;
        }
        m_oauthLookupPending = false;
        if (m_exiting) co_return;
        m_accountViewModel.SetAuthAvailability(availability);
        m_accountViewModel.OAuthGoogleVisibility(providers[0] ? Visibility::Visible : Visibility::Collapsed);
        m_accountViewModel.OAuthQqVisibility(providers[1] ? Visibility::Visible : Visibility::Collapsed);
        m_accountViewModel.OAuthWechatVisibility(providers[2] ? Visibility::Visible : Visibility::Collapsed);
    }

    winrt::fire_and_forget App::LoadAccountAgreements()
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        using ::winrt::Osmium::ViewModels::AgreementLoadState;
        if (m_exiting || !m_account || m_accountViewModel.IsSignedIn() ||
            m_accountViewModel.AgreementLoadingVisibility() == ::winrt::Microsoft::UI::Xaml::Visibility::Visible) co_return;
        const std::uint64_t revision = ++m_accountAgreementLoadRevision;
        m_accountAgreementManifest.reset();
        m_account->SetAgreementConsent(std::nullopt);
        m_accountViewModel.SetAgreementState(AgreementLoadState::Loading);
        const ::winrt::apartment_context uiThread;
        std::optional<::Osmium::Core::AgreementManifest> manifest;
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            manifest = m_account->GetAgreements();
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn(::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        try { co_await uiThread; }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            co_return;
        }
        if (m_exiting || revision != m_accountAgreementLoadRevision) co_return;
        if (m_accountViewModel.IsSignedIn()) manifest.reset();
        m_accountAgreementManifest = std::move(manifest);
        m_accountViewModel.SetAgreementState(m_accountAgreementManifest ? AgreementLoadState::Ready : AgreementLoadState::Unavailable);
    }

    void App::UpdateAccountAgreementConsent()
    {
        if (!m_account) return;
        if (m_accountAgreementManifest && m_accountViewModel.AgreementsReady() &&
            m_accountViewModel.AgreementTermsChecked() && m_accountViewModel.AgreementPrivacyChecked())
            m_account->SetAgreementConsent(m_accountAgreementManifest);
        else
            m_account->SetAgreementConsent(std::nullopt);
    }

    winrt::fire_and_forget App::OpenAccountAgreement(::winrt::hstring id)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (!m_account || m_exiting) co_return;
        constexpr std::array<std::wstring_view, 4> ids{L"terms", L"privacy", L"cross-border", L"recipients"};
        const std::wstring_view requested{id};
        const std::size_t index = static_cast<std::size_t>(std::ranges::find(ids, requested) - ids.begin());
        if (index == ids.size()) co_return;
        std::wstring path = L"/api/legal/" + std::wstring(requested);
        if (m_accountAgreementManifest) path += L"?v=" + m_accountAgreementManifest->documents[index].hash;
        try
        {
            const ::winrt::Windows::Foundation::Uri uri{m_account->ResolveServiceUrl(path)};
            if (!co_await ::winrt::Windows::System::Launcher::LaunchUriAsync(uri) && m_logging)
                m_logging->Warn("Could not open account agreement.");
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn(::winrt::to_string(error.message()));
        }
    }

    winrt::fire_and_forget App::ConfirmAccountAgreements(winrt::hstring action)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_account || m_accountAgreementPrompt) co_return;
        m_accountAgreementPrompt = true;
        bool accepted = false;
        try
        {
            const winrt::apartment_context uiThread;
            std::optional<::Osmium::Core::AgreementManifest> manifest;
            co_await winrt::resume_background();
            try
            {
                const WorkerApartment apartment;
                manifest = m_account->GetAgreements();
            }
            catch (winrt::hresult_error const&) {}
            catch (std::exception const&) {}
            co_await uiThread;
            if (!m_exiting)
            {
                if (!manifest)
                {
                    ShowErrorDialog(::Osmium::Core::LocalizationService::GetString(L"Acc_AgreementsRetry"));
                }
                else
                {
                    using namespace Microsoft::UI::Xaml;
                    using namespace Microsoft::UI::Xaml::Controls;
                    using ::Osmium::Core::LocalizationService;
                    const FrameworkElement content = m_window.Content().as<FrameworkElement>();
                    const auto root = content.XamlRoot();
                    if (root)
                    {
                        ContentDialog dialog;
                        dialog.XamlRoot(root);
                        dialog.RequestedTheme(content.ActualTheme());
                        dialog.Title(box_value(hstring(LocalizationService::GetString(L"Acc_AgreementsTitle"))));
                        dialog.PrimaryButtonText(LocalizationService::GetString(L"Dialog_Ok"));
                        dialog.CloseButtonText(LocalizationService::GetString(L"Dialog_Cancel"));
                        dialog.IsPrimaryButtonEnabled(false);
                        StackPanel panel;
                        panel.Spacing(8);
                        constexpr std::array<std::wstring_view, 4> labels{
                            L"Acc_Terms", L"Acc_Privacy", L"Acc_CrossBorder", L"Acc_Recipients"};
                        for (std::size_t i = 0; i < labels.size(); ++i)
                        {
                            const ::Osmium::Core::AgreementDocument& document = manifest->documents[i];
                            HyperlinkButton link;
                            link.Content(box_value(hstring(LocalizationService::GetString(labels[i]))));
                            link.NavigateUri(winrt::Windows::Foundation::Uri(m_account->ResolveServiceUrl(
                                L"/api/legal/" + document.id + L"?v=" + document.hash)));
                            panel.Children().Append(link);
                        }
                        CheckBox terms, privacy;
                        const std::wstring read = LocalizationService::GetString(L"Acc_AgreementRead") + L" ";
                        terms.Content(box_value(hstring(read + LocalizationService::GetString(labels[0]))));
                        privacy.Content(box_value(hstring(read + LocalizationService::GetString(labels[1]))));
                        panel.Children().Append(terms);
                        panel.Children().Append(privacy);
                        const auto update = [&](auto const&, RoutedEventArgs const&)
                        {
                            const auto termsState = terms.IsChecked();
                            const auto privacyState = privacy.IsChecked();
                            dialog.IsPrimaryButtonEnabled(termsState && termsState.Value() && privacyState && privacyState.Value());
                        };
                        const auto termsChecked = terms.Checked(winrt::auto_revoke, update);
                        const auto termsUnchecked = terms.Unchecked(winrt::auto_revoke, update);
                        const auto privacyChecked = privacy.Checked(winrt::auto_revoke, update);
                        const auto privacyUnchecked = privacy.Unchecked(winrt::auto_revoke, update);
                        dialog.Content(panel);
                        accepted = co_await dialog.ShowAsync() == ContentDialogResult::Primary;
                        if (accepted && !m_exiting)
                        {
                            ++m_accountAgreementLoadRevision;
                            m_accountAgreementManifest = std::move(manifest);
                            m_accountViewModel.SetAgreementState(::winrt::Osmium::ViewModels::AgreementLoadState::Ready);
                            m_accountViewModel.AgreementTermsChecked(true);
                            m_accountViewModel.AgreementPrivacyChecked(true);
                            m_account->SetAgreementConsent(m_accountAgreementManifest);
                        }
                    }
                }
            }
        }
        catch (winrt::hresult_error const& error)
        {
            if (!m_exiting) ShowErrorDialog(error.message());
        }
        catch (std::exception const& error)
        {
            if (!m_exiting) ShowErrorDialog(winrt::to_hstring(error.what()));
        }
        m_accountAgreementPrompt = false;
        if (accepted && !m_exiting && m_account->HasAgreementConsent()) HandleAccountAction(action);
    }

    void App::HandleAccountAction(winrt::hstring const& action)
    {
        const std::wstring_view name{action};
        if (name == L"RefreshAuthAvailability") { RefreshOAuthProviders(); return; }
        if (name == L"LoadAccountAgreements") { LoadAccountAgreements(); return; }
        if (name == L"AgreementConsentChanged") { UpdateAccountAgreementConsent(); return; }
        if (name.starts_with(L"AgreementLink:"))
        {
            OpenAccountAgreement(::winrt::hstring{name.substr(14)});
            return;
        }
        const bool requiresAgreements = name == L"SignIn" || name == L"SendRegistrationCode" ||
            name == L"PrepareRegistrationStep" || name == L"PrepareRegistrationWithCode" ||
            name == L"CompleteRegistration" || name == L"SignInWithKey" || name == L"VerifyTwoFa" ||
            name == L"StartQrLogin" || name == L"SendRecoveryLoginCode" || name == L"ConfirmRecoveryLogin" ||
            name.starts_with(L"OAuth:");
        if (requiresAgreements && m_account && !m_account->HasAgreementConsent())
        {
            ConfirmAccountAgreements(action);
            return;
        }
        if (action == L"SignIn") SignIn();
        else if (action == L"SendRegistrationCode") SendRegistrationCode();
        else if (action == L"PrepareRegistrationStep") PrepareRegistrationStep(false);
        else if (action == L"PrepareRegistrationWithCode") PrepareRegistrationStep(true);
        else if (action == L"CompleteRegistration") CompleteRegistration();
        else if (action == L"SignInWithKey") SignInWithKey();
        else if (action == L"VerifyTwoFa") VerifyTwoFa();
        else if (action == L"StartTwoFaSetup") StartTwoFaSetup();
        else if (action == L"ConfirmTwoFaSetup") ConfirmTwoFaSetup();
        else if (action == L"RemoveTwoFa") RemoveTwoFa();
        else if (action == L"CancelTwoFaSetup")
        {
            ++m_twoFaSetupRevision;
            m_twoFaSetupToken.clear();
        }
        else if (action == L"SendLoginKeyCreationCode") SendLoginKeyCreationCode();
        else if (action == L"CreateLoginKey") CreateLoginKey();
        else if (action == L"DeleteLoginKey") DeleteLoginKey();
        else if (action == L"StartQrLogin") StartQrLogin();
        else if (action == L"CancelQrLogin") CancelQrLogin();
        else if (action == L"LookupRecovery") LookupRecovery();
        else if (action == L"SendPasswordResetCode") SendPasswordResetCode();
        else if (action == L"SendRecoveryLoginCode") SendRecoveryLoginCode();
        else if (action == L"ConfirmPasswordReset") ConfirmPasswordReset();
        else if (action == L"ConfirmRecoveryLogin") ConfirmRecoveryLogin();
        else if (action == L"SignOut" || action == L"SignOutAll") SignOut(action == L"SignOutAll");
        else if (action == L"DeleteAccount") DeleteAccount();
        else if (action == L"RandomRegistrationUsername" || action == L"RandomProfileUsername")
        {
            const bool registration = action == L"RandomRegistrationUsername";
            if (registration ? m_accountViewModel.RegistrationVisibility() != ::winrt::Microsoft::UI::Xaml::Visibility::Visible :
                !m_accountViewModel.CanEditAccountProfile()) return;
            try
            {
                const ::winrt::hstring username{::Osmium::Core::AccountService::GenerateUsername()};
                if (registration) m_accountViewModel.RegistrationUsername(username);
                else m_accountViewModel.AccountUsername(username);
            }
            catch (const std::exception& error)
            {
                if (m_logging) m_logging->Warn(error.what());
                m_accountViewModel.SetLocalizedAccountStatus(L"Acc_UsernameGenerationFailed", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            }
        }
        else if (action == L"UpdateAccountProfile") UpdateAccountProfile();
        else if (action == L"ChangeAccountAvatar") ChangeAccountAvatar();
        else if (action == L"RefreshBlacklist") RefreshBlacklist();
        else if (action == L"RefreshLoginKeys") RefreshLoginKeys();
        else if (action == L"RemoveBlacklistUser") RemoveBlacklistUser();
        else if (action == L"RefreshAccountHistory") RefreshAccountHistory();
        else if (action == L"RefreshLoginHistory") LoadAccountHistoryPage(false, 0);
        else if (action == L"PreviousLoginHistory") LoadAccountHistoryPage(false, -1);
        else if (action == L"NextLoginHistory") LoadAccountHistoryPage(false, 1);
        else if (action == L"RefreshRemoteHistory") LoadAccountHistoryPage(true, 0);
        else if (action == L"PreviousRemoteHistory") LoadAccountHistoryPage(true, -1);
        else if (action == L"NextRemoteHistory") LoadAccountHistoryPage(true, 1);
        else if (action == L"RefreshNativeAccountStatus") RefreshNativeAccountStatus();
        else if (action == L"SendEmailChangeCode") SendEmailChangeCode();
        else if (action == L"ConfirmEmailChange") ConfirmEmailChange();
        else if (action == L"SendPasswordSetupCode") SendPasswordSetupCode();
        else if (action == L"ConfirmPasswordSetup") ConfirmPasswordSetup();
        else if (action == L"SendRecoveryEmailCode") SendRecoveryEmailCode();
        else if (action == L"ConfirmRecoveryEmail") ConfirmRecoveryEmail();
        else if (action == L"RemoveRecoveryEmail") RemoveRecoveryEmail();
        else if (action == L"SendRemoveRecoveryEmailCode") SendRemoveRecoveryEmailCode();
        else if (action == L"SendAccountLockCode") SendAccountLockCode();
        else if (action == L"SendAccountUnlockCode") SendAccountUnlockCode();
        else if (action == L"LockAccount") LockAccount();
        else if (action == L"UnlockAccount") UnlockAccount();
        else if (action == L"BindOAuthProvider") BindOAuthProvider();
        else if (action == L"RefreshOAuthBindings") RefreshOAuthBindings();
        else if (action == L"UnbindOAuthProvider") UnbindOAuthProvider();
        else if (action == L"NavigateSettings") m_window.NavigateTo(L"Settings");
        else if (action == L"ManageTouchLayouts" && m_account && m_account->IsLoggedIn())
        {
            LoadTouchLayouts(true);
            ShowTouchLayoutsDialog();
        }
        else if (action == L"OAuth:google") SignInWithOAuth(L"google");
        else if (action == L"OAuth:qq") SignInWithOAuth(L"qq");
        else if (action == L"OAuth:wechat") SignInWithOAuth(L"wechat");
    }

    void App::SignIn()
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.SetAccountStatus(error.message(), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            return;
        }
        const std::wstring email(m_accountViewModel.AccountEmail());
        const std::wstring password(m_accountViewModel.AccountPassword());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateSigningIn", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, email, password]
                    {
                        bool succeeded = false;
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        std::wstring accountName;
                        std::wstring twoFaToken;
                        if (auto self = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto response = self->ResolveCaptcha(self->m_account->Login(email, password), true);
                                succeeded = response.ok;
                                code = response.code;
                                twoFaToken = response.twoFaToken;
                                if (succeeded)
                                    accountName = self->m_account->Username().empty() ? self->m_account->Email() : self->m_account->Username();
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher)
                        {
                            dispatcher.TryEnqueue([weak, succeeded, code, twoFaToken = std::move(twoFaToken), accountName = std::move(accountName)]
                                                  {
                                                      if (auto self = weak.get())
                                                      {
                                                          self->m_accountViewModel.AccountPassword(L"");
                                                          if (code == ::Osmium::Core::OsmiumErrorCode::TwoFaRequired && !twoFaToken.empty())
                                                          {
                                                              self->m_twoFaToken = twoFaToken;
                                                              self->m_accountViewModel.TwoFaCodeVisibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
                                                              self->m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateTwoFaPrompt", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
                                                              return;
                                                          }
                                                          if (succeeded) self->m_accountViewModel.SetLocalizedAccountStatusFormat(L"Acc_StateSignedInFmt", ::winrt::hstring{accountName}, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success);
                                                          else self->m_accountViewModel.SetAccountStatus(AccountError(code, LocalizationService::GetString(L"Acc_StateSignInFailedPrefix")), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                                                          if (succeeded) self->OnAccountAuthenticated();
                                                          if (succeeded)
                                                          {
                                                              self->m_twoFaToken.clear();
                                                              self->m_accountViewModel.TwoFaCodeVisibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
                                                          }
                                                      }
                                                  });
                        }
                    }).detach();
    }

    void App::LookupRecovery()
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.SetAccountStatus(error.message(), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error); return;
        }
        const std::wstring email(m_accountViewModel.AccountEmail());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateLookingUpRecovery", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, email]
                    {
                        std::wstring token;
                        std::wstring options;
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->LookupAccountRecovery(email);
                                code = result.code;
                                if (result.ok && result.data && result.data.ValueType() == winrt::Windows::Data::Json::JsonValueType::Object)
                                {
                                    auto data = result.data.GetObject();
                                    token = data.GetNamedString(L"recovery_token", L"");
                                    if (data.HasKey(L"channels"))
                                        for (auto const& entry : data.GetNamedArray(L"channels"))
                                        {
                                            if (entry.ValueType() != winrt::Windows::Data::Json::JsonValueType::Object) continue;
                                            auto channel = entry.GetObject();
                                            const auto kind = channel.GetNamedString(L"channel", L"");
                                            const auto masked = channel.GetNamedString(L"masked", L"");
                                            options += kind + L"  " + masked + L"\n";
                                        }
                                }
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, token = std::move(token), options = std::move(options), code]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      app->m_recoveryToken = token;
                                                                      app->m_accountViewModel.RecoveryTokenStatus(token.empty() ?
                                                                                                                  LocalizationService::Format(L"Acc_StateNoRecoveryFmt", std::array{std::to_wstring(code)}) : options);
                                                                  }
                                                              });
                    }).detach();
    }

    winrt::hstring App::SelectedRecoveryChannel() const
    {
        return m_accountViewModel.RecoveryChannelIndex() == 1 ? L"recovery" : L"primary";
    }

    void App::SendPasswordResetCode()
    {
        if (m_recoveryToken.empty())
        {
            m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateFindRecoveryFirst", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational); return;
        }
        SendRecoveryAction(false);
    }

    void App::SendRecoveryLoginCode()
    {
        if (m_recoveryToken.empty())
        {
            m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateFindRecoveryFirst", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational); return;
        }
        SendRecoveryAction(true);
    }

    void App::SendRecoveryAction(bool login)
    {
        const auto token = std::wstring(m_recoveryToken);
        const auto email = std::wstring(m_accountViewModel.ConfirmEmail());
        const auto channel = std::wstring(SelectedRecoveryChannel());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateSendingRecoveryCode", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, token, email, channel, login]
                    {
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        bool ok = false;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = app->ResolveCaptcha(login ? app->m_account->SendRecoveryLoginCode(token, email) :
                                                                        app->m_account->SendPasswordResetCode(token, channel, email));
                                code = result.code;
                                ok = result.ok;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, code]
                                                              {
                                                                  if (auto app = weak.get()) app->m_accountViewModel.AccountStatus(ok ? LocalizationService::GetString(L"Acc_StateRecoveryCodeSent") :
                                                                                                                                   LocalizationService::Format(L"Acc_StateRecoveryCodeFailedFmt", std::array{std::to_wstring(code)}));
                                                              });
                    }).detach();
    }

    void App::ConfirmPasswordReset()
    {
        const auto token = std::wstring(m_recoveryToken);
        const auto email = std::wstring(m_accountViewModel.ConfirmEmail());
        const auto channel = std::wstring(SelectedRecoveryChannel());
        const std::wstring code(m_accountViewModel.RecoveryCode());
        const std::wstring password(m_accountViewModel.NewPassword());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        std::thread([weak = get_weak(), dispatcher, token, email, channel, code, password]
                    {
                        int resultCode = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        bool ok = false;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = app->ResolveCaptcha(app->m_account->ConfirmPasswordReset(token, channel, email, code, password));
                                resultCode = result.code;
                                ok = result.ok;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, resultCode]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      app->m_accountViewModel.AccountStatus(ok ? LocalizationService::GetString(L"Acc_StatePasswordReset") :
                                                                                                            LocalizationService::Format(L"Acc_StatePasswordResetFailedFmt", std::array{std::to_wstring(resultCode)}));
                                                                      if (ok) app->m_accountViewModel.NewPassword(L"");
                                                                  }
                                                              });
                    }).detach();
    }

    void App::ConfirmRecoveryLogin()
    {
        const auto token = std::wstring(m_recoveryToken);
        const auto email = std::wstring(m_accountViewModel.ConfirmEmail());
        const std::wstring code(m_accountViewModel.RecoveryCode());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        std::thread([weak = get_weak(), dispatcher, token, email, code]
                    {
                        bool ok = false;
                        int resultCode = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = app->ResolveCaptcha(app->m_account->ConfirmRecoveryLogin(token, email, code), true);
                                ok = result.ok;
                                resultCode = result.code;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, resultCode]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      if (ok) app->OnAccountAuthenticated();
                                                                      app->m_accountViewModel.SetAccountStatus(ok ? LocalizationService::GetString(L"Acc_StateRecoveryLoginSucceeded") : AccountError(resultCode, LocalizationService::GetString(L"Acc_StateRecoveryLoginFailedPrefix")),
                                                                        ok ? ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success : ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                                                                  }
                                                              });
                    }).detach();
    }

    namespace
    {
        std::wstring RegistrationEmailKey(std::wstring_view email)
        {
            const auto first = email.find_first_not_of(L" \t\r\n");
            if (first == std::wstring_view::npos) return {};
            const auto last = email.find_last_not_of(L" \t\r\n");
            std::wstring key(email.substr(first, last - first + 1));
            std::ranges::transform(key, key.begin(), [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
            return key;
        }
    }

    int App::RegistrationCooldownSeconds(std::wstring_view email) const
    {
        const auto found = m_registrationCooldowns.find(RegistrationEmailKey(email));
        if (found == m_registrationCooldowns.end()) return 0;
        const auto remaining = found->second - std::chrono::steady_clock::now();
        return remaining > std::chrono::steady_clock::duration::zero()
            ? static_cast<int>(std::chrono::ceil<std::chrono::seconds>(remaining).count()) : 0;
    }

    void App::SetRegistrationCooldown(std::wstring_view email, unsigned long long seconds)
    {
        const auto duration = std::chrono::seconds(std::min(seconds ? seconds : 60ULL, 86400ULL));
        m_registrationCooldowns.insert_or_assign(RegistrationEmailKey(email), std::chrono::steady_clock::now() + duration);
        TickRegistrationCooldown();
    }

    void App::TickRegistrationCooldown()
    {
        if (m_registrationCooldowns.empty() && m_accountViewModel.CanResendRegistrationCode()) return;
        const auto now = std::chrono::steady_clock::now();
        std::erase_if(m_registrationCooldowns, [now](auto const& entry) { return entry.second <= now; });
        m_accountViewModel.SetRegistrationCooldown(RegistrationCooldownSeconds(std::wstring_view(m_accountViewModel.AccountEmail())));
    }

    winrt::fire_and_forget App::PrepareRegistrationStep(bool useExistingCode)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || m_registrationPreparing || m_registrationSending) co_return;
        try
        {
            InitializeAccount();
        }
        catch (::winrt::hresult_error const& error)
        {
            m_accountViewModel.SetAccountStatus(error.message(), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            co_return;
        }
        const std::wstring email(m_accountViewModel.AccountEmail());
        std::wstring username(m_accountViewModel.RegistrationUsername());
        const bool codeAlreadySent = RegistrationCooldownSeconds(email) > 0;
        m_registrationPreparing = true;
        const auto resetPreparing = wil::scope_exit([this] { m_registrationPreparing = false; });
        const ::winrt::apartment_context uiThread;
        bool enabled = true, requiresCode = true, ok = false, codeRequested = false;
        unsigned long long cooldown = 60;
        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateRequestingCode", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            if (username.empty()) username = ::Osmium::Core::AccountService::GenerateUsername();
            const ::Osmium::Core::AccountApiResult config = m_account->GetRegistrationConfig();
            if (config.ok && config.data && config.data.ValueType() == ::winrt::Windows::Data::Json::JsonValueType::Object)
            {
                const ::winrt::Windows::Data::Json::JsonObject data = config.data.GetObject();
                enabled = data.GetNamedBoolean(L"enabled", true);
                requiresCode = data.GetNamedBoolean(L"verify_email", true);
            }
            if (enabled && requiresCode && !useExistingCode && !codeAlreadySent)
            {
                const ::Osmium::Core::AccountApiResult result = ResolveCaptcha(m_account->SendRegistrationCode(email));
                ok = result.ok;
                code = result.code;
                codeRequested = ok || code == ::Osmium::Core::OsmiumErrorCode::OtpCooldown;
                cooldown = result.retryAfterSeconds.value_or(60);
            }
            else ok = enabled;
        }
        catch (::winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn("Registration preparation failed: " + ::winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(std::string("Registration preparation failed: ") + error.what());
        }
        co_await uiThread;
        if (m_exiting) co_return;
        if (codeRequested) SetRegistrationCooldown(email, cooldown);
        if (m_accountViewModel.RegistrationVisibility() != ::winrt::Microsoft::UI::Xaml::Visibility::Visible ||
            m_accountViewModel.AccountEmail() != email) co_return;
        if (!enabled)
            m_accountViewModel.SetLocalizedAccountStatus(L"Acc_RegistrationDisabled", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Warning);
        else if (ok)
            m_accountViewModel.RegistrationPrepared(email, username, requiresCode);
        else
            m_accountViewModel.SetAccountStatus(AccountError(code, LocalizationService::GetString(L"Acc_StateRequestFailedPrefix")), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
    }

    void App::SendRegistrationCode()
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.SetAccountStatus(error.message(), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            return;
        }
        const std::wstring email(m_accountViewModel.AccountEmail());
        if (m_registrationSending || m_registrationPreparing || RegistrationCooldownSeconds(email) > 0) return;
        m_registrationSending = true;
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateRequestingCode", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, email]
                    {
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        bool ok = false;
                        std::optional<unsigned long long> retryAfter;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = app->ResolveCaptcha(app->m_account->SendRegistrationCode(email));
                                ok = result.ok;
                                code = result.code;
                                retryAfter = result.retryAfterSeconds;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, email, ok, code, retryAfter]
                            {
                                if (auto app = weak.get())
                                {
                                    app->m_registrationSending = false;
                                    if (ok || code == ::Osmium::Core::OsmiumErrorCode::OtpCooldown)
                                        app->SetRegistrationCooldown(email, retryAfter.value_or(60));
                                    if (app->m_accountViewModel.AccountEmail() == email)
                                        app->m_accountViewModel.SetAccountStatus(ok ? LocalizationService::GetString(L"Acc_StateVerificationCodeSent") :
                                            AccountError(code, LocalizationService::GetString(L"Acc_StateRequestFailedPrefix")),
                                                                        ok ? ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success : ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                                }
                            });
                    }).detach();
    }

    void App::CompleteRegistration()
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.SetAccountStatus(error.message(), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            return;
        }
        if (m_registrationSubmitting) return;
        m_registrationSubmitting = true;
        const std::wstring email(m_accountViewModel.AccountEmail());
        const std::wstring username(m_accountViewModel.RegistrationUsername());
        const std::wstring password(m_accountViewModel.AccountPassword());
        const std::wstring code(m_accountViewModel.RegistrationCode());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateCreatingAccount", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, email, username, password, code]
                    {
                        int resultCode = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        bool ok = false;
                        std::wstring accountName;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = app->ResolveCaptcha(app->m_account->ConfirmRegistration(email, username, password, code), true);
                                ok = result.ok;
                                resultCode = result.code;
                                if (ok) accountName = app->m_account->Username().empty()
                                    ? app->m_account->Email() : app->m_account->Username();
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, email, ok, resultCode, accountName = std::move(accountName)]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      app->m_registrationSubmitting = false;
                                                                      if (!ok && (resultCode == ::Osmium::Core::OsmiumErrorCode::OtpInvalid ||
                                                                          resultCode == ::Osmium::Core::OsmiumErrorCode::OtpExpired ||
                                                                          resultCode == ::Osmium::Core::OsmiumErrorCode::OtpTooManyAttempts ||
                                                                          resultCode == ::Osmium::Core::OsmiumErrorCode::InvalidOtpFormat))
                                                                          app->m_accountViewModel.RegistrationCodeRejected(email);
                                                                      if (ok) app->m_accountViewModel.SetLocalizedAccountStatusFormat(L"Acc_StateAccountCreatedFmt", ::winrt::hstring{accountName}, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success);
                                                                      else app->m_accountViewModel.SetAccountStatus(AccountError(resultCode, LocalizationService::GetString(L"Acc_StateRegistrationFailedPrefix")), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                                                                      if (ok)
                                                                      {
                                                                          app->OnAccountAuthenticated();
                                                                          app->m_accountViewModel.AccountPassword(L"");
                                                                          app->m_accountViewModel.RegistrationCode(L"");
                                                                      }
                                                                  }
                                                              });
                    }).detach();
    }

    void App::VerifyTwoFa()
    {
        if (m_twoFaToken.empty())
        {
            m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateStartSignInFirst", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
            return;
        }
        const std::wstring token(m_twoFaToken);
        const std::wstring code(m_accountViewModel.TwoFaCode());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateVerifyingCode", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, token, code]
                    {
                        bool succeeded = false;
                        int resultCode = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        if (auto self = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = self->ResolveCaptcha(self->m_account->VerifyTwoFaLogin(token, code), true);
                                succeeded = result.ok;
                                resultCode = result.code;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, succeeded, resultCode]
                                                              {
                                                                  if (auto self = weak.get())
                                                                  {
                                                                      if (succeeded || resultCode == ::Osmium::Core::OsmiumErrorCode::TwoFaExpired)
                                                                      {
                                                                          self->m_twoFaToken.clear();
                                                                          self->m_accountViewModel.TwoFaCodeVisibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
                                                                      }
                                                                      if (succeeded) self->OnAccountAuthenticated();
                                                                      self->m_accountViewModel.SetAccountStatus(succeeded ? LocalizationService::GetString(L"Acc_StateTwoFaVerified") :
                                                                                                             AccountError(resultCode, LocalizationService::GetString(L"Acc_StateVerificationFailedPrefix")),
                                                                        succeeded ? ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success : ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                                                                  }
                                                              });
                    }).detach();
    }

    void App::SignInWithKey()
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.SetAccountStatus(error.message(), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            return;
        }
        const std::wstring key(m_accountViewModel.LoginKey());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateSigningInKey", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, key]
                    {
                        bool succeeded = false;
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        std::wstring accountName;
                        std::wstring twoFaToken;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = app->ResolveCaptcha(app->m_account->LoginWithKey(key), true);
                                succeeded = result.ok;
                                code = result.code;
                                twoFaToken = result.twoFaToken;
                                if (succeeded) accountName = app->m_account->Username().empty()
                                    ? app->m_account->Email() : app->m_account->Username();
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, succeeded, code, twoFaToken = std::move(twoFaToken), accountName = std::move(accountName)]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      if (code == ::Osmium::Core::OsmiumErrorCode::TwoFaRequired && !twoFaToken.empty())
                                                                      {
                                                                          app->m_twoFaToken = twoFaToken;
                                                                          app->m_accountViewModel.TwoFaCodeVisibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
                                                                          app->m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateTwoFaPrompt", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
                                                                          app->m_accountViewModel.LoginKey(L"");
                                                                          return;
                                                                      }
                                                                      if (succeeded) app->m_accountViewModel.SetLocalizedAccountStatusFormat(L"Acc_StateSignedInFmt", ::winrt::hstring{accountName}, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success);
                                                                      else app->m_accountViewModel.SetAccountStatus(AccountError(code, LocalizationService::GetString(L"Acc_StateSignInFailedPrefix")), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                                                                      if (succeeded) app->OnAccountAuthenticated();
                                                                      if (succeeded) app->m_accountViewModel.LoginKey(L"");
                                                                  }
                                                              });
                    }).detach();
    }

    void App::SignInWithOAuth(std::wstring const& provider)
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.SetAccountStatus(error.message(), ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            return;
        }
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.SetLocalizedAccountStatusFormat(L"Acc_StateWaitingProviderFmt", ::winrt::hstring{provider}, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        std::thread([weak = get_weak(), dispatcher, provider]
                    {
                        bool succeeded = false;
                        bool requiresTwoFa = false;
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        std::wstring token;
                        std::wstring accountName;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->CompleteOAuthLogin(provider);
                                succeeded = result.ok;
                                requiresTwoFa = result.code == ::Osmium::Core::OsmiumErrorCode::TwoFaRequired;
                                code = result.code;
                                token = result.twoFaToken;
                                if (succeeded) accountName = app->m_account->Username().empty()
                                    ? app->m_account->Email() : app->m_account->Username();
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, succeeded, requiresTwoFa, code,
                                                              token = std::move(token), accountName = std::move(accountName)]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      if (requiresTwoFa && !token.empty())
                                                                      {
                                                                          app->m_twoFaToken = token;
                                                                          app->m_accountViewModel.TwoFaCodeVisibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
                                                                          app->m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateTwoFaPrompt", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
                                                                      }
                                                                      else
                                                                      {
                                                                          if (succeeded) app->OnAccountAuthenticated();
                                                                          if (succeeded)
                                                                              app->m_accountViewModel.SetLocalizedAccountStatusFormat(L"Acc_StateSignedInFmt", ::winrt::hstring{accountName}, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success);
                                                                          else
                                                                              app->m_accountViewModel.SetLocalizedAccountStatusFormat(L"Acc_StateOAuthFailedFmt", ::winrt::hstring{std::to_wstring(code)}, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
                                                                      }
                                                                  }
                                                              });
                    }).detach();
    }

    std::wstring App::SelectedOAuthProvider() const
    {
        switch (m_accountViewModel.OauthProviderIndex())
        {
            case 1: return L"qq";
            case 2: return L"wechat";
            case 0: return L"google";
            default: return {};
        }
    }

    void App::BindOAuthProvider()
    {
        const auto provider = SelectedOAuthProvider();
        if (provider.empty()) return;
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateCompleteProvider"));
        std::thread([weak = get_weak(), dispatcher, provider]
                    {
                        bool ok = false;
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->CompleteOAuthBinding(provider);
                                ok = result.ok;
                                code = result.code;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, code]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      if (ok) app->RefreshOAuthBindings();
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? LocalizationService::GetString(L"Acc_StateProviderLinked") :
                                                                                                                                   LocalizationService::Format(L"Acc_StateProviderLinkFailedFmt", std::array{std::to_wstring(code)}));
                                                                  }
                                                              });
                    }).detach();
    }

    void App::UnbindOAuthProvider()
    {
        const auto provider = SelectedOAuthProvider();
        if (provider.empty()) return;
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        std::thread([weak = get_weak(), dispatcher, provider]
                    {
                        bool ok = false;
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->UnbindOAuthProvider(provider);
                                ok = result.ok;
                                code = result.code;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, code]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      if (ok) app->RefreshOAuthBindings();
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? LocalizationService::GetString(L"Acc_StateProviderUnlinked") :
                                                                                                                                   LocalizationService::Format(L"Acc_StateProviderUnlinkFailedFmt", std::array{std::to_wstring(code)}));
                                                                  }
                                                              });
                    }).detach();
    }

}
