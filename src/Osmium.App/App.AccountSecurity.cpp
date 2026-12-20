module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Windows.Data.Json;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml;
import winrt.Osmium.ViewModels;
import Osmium.Core.AccountModels;
import Osmium.Core.AccountService;
import Osmium.Core.LocalizationService;
import Osmium.Core.QuickLaunchHostService;

namespace winrt::Osmium::implementation
{
    using ::Osmium::Core::LocalizationService;
    void App::SignOut()
    {
        CloseMessagePreviews();
        ResetAccountHistory();
        m_quickLaunchSigningOut = true;
        RefreshConnectCooldown();
        ++m_quickLaunchAppsRevision;
        m_quickLaunchAppsLoading = false;
        m_quickLaunchViewModel.ReplaceSavedApps(winrt::single_threaded_vector<winrt::Osmium::ViewModels::QuickLaunchEntry>().GetView());
        CancelQuickLaunch(L"");
        RefreshQuickLaunchPageState();
        ++m_deviceListRevision;
        ApplyAccountDeviceList({});
        if (m_quickLaunchHost) m_quickLaunchHost->UpdatePolicy({}, std::wstring(m_deviceId), false, false);
        RunAccountAction(L"Acc_StateSigningOut", L"Acc_StateSignedOut",
                         [](::Osmium::Core::AccountService& account)
                         {
                             return account.LogoutRemote();
                         }, true);
        m_accountViewModel.AccountStatus(LocalizationService::GetString(L"Acc_StateNotSignedIn"));
    }

    template<typename Operation>
    void App::RunAccountAction(std::wstring_view progressKey, std::wstring_view successKey, Operation&& operation, bool signingOut)
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.AccountSecurityStatus(error.message());
            return;
        }
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(progressKey));
        std::wstring resultKey(successKey);
        std::thread([weak = get_weak(), dispatcher, resultKey = std::move(resultKey), signingOut, operation = std::forward<Operation>(operation)]() mutable
                    {
                        bool ok = false;
                        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const WorkerApartment apartment;
                                const auto result = app->ResolveCaptcha(operation(*app->m_account));
                                ok = result.ok;
                                code = result.code;
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, code, resultKey = std::move(resultKey), signingOut]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      const std::wstring success = LocalizationService::GetString(resultKey);
                                                                      app->m_accountViewModel.SetAvatarData(app->m_account->IsLoggedIn() ? app->m_account->AvatarData() : std::wstring{});
                                                                      if (signingOut)
                                                                      {
                                                                          app->m_quickLaunchSigningOut = false;
                                                                          app->m_accountViewModel.IsSignedIn(app->m_account->IsLoggedIn());
                                                                      }
                                                                      app->UpdateQuickLaunchPolicy();
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? success :
                                                                                                                    AccountError(code, LocalizationService::GetString(L"Acc_StateRequestFailedPrefix")));
                                                                      if (ok)
                                                                      {
                                                                          const std::array details{
                                                                              success,
                                                                              LocalizationService::GetString(app->m_account->HasEmail() ? L"Acc_StateSet" : L"Acc_StateMissing"),
                                                                              LocalizationService::GetString(app->m_account->HasPassword() ? L"Acc_StateSet" : L"Acc_StateMissing"),
                                                                              LocalizationService::GetString(app->m_account->TwoFaEnabled() ? L"Acc_StateEnabled" : L"Acc_StateDisabled"),
                                                                              LocalizationService::GetString(app->m_account->RecoveryEmail().empty() ? L"Acc_StateNotSet" : L"Acc_StateSet")};
                                                                          app->m_accountViewModel.AccountSecurityStatus(LocalizationService::Format(L"Acc_StateSecuritySummaryFmt", details));
                                                                      }
                                                                  }
                                                              });
                    }).detach();
    }

    void App::StartTwoFaSetup()
    {
        try
        {
            InitializeAccount();
        }
        catch (winrt::hresult_error const& error)
        {
            m_accountViewModel.AccountSecurityStatus(error.message()); return;
        }
        const auto password = std::wstring(m_accountViewModel.TwoFaPassword());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateStartingTwoFa"));
        std::thread([weak = get_weak(), dispatcher, password]
                    {
                        bool ok{};
                        int code{ ::Osmium::Core::OsmiumErrorCode::NetworkError };
                        std::wstring token, secret, uri;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->StartTwoFaSetup(password);
                                ok = result.ok;
                                code = result.code;
                                if (ok && result.data && result.data.ValueType() == winrt::Windows::Data::Json::JsonValueType::Object)
                                {
                                    const auto data = result.data.GetObject();
                                    token = std::wstring(data.GetNamedString(L"setup_token", L""));
                                    secret = std::wstring(data.GetNamedString(L"secret", L""));
                                    uri = std::wstring(data.GetNamedString(L"otpauth_uri", L""));
                                }
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, code, token = std::move(token), secret = std::move(secret), uri = std::move(uri)]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      app->m_twoFaSetupToken = token;
                                                                      app->m_accountViewModel.TwoFaSetupInfo(ok ? LocalizationService::Format(L"Acc_StateTwoFaSecretFmt", std::array{secret, uri}) : LocalizationService::Format(L"Acc_StateTwoFaFailedFmt", std::array{std::to_wstring(code)}));
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? LocalizationService::GetString(L"Acc_StateTwoFaSetupHint") : LocalizationService::GetString(L"Acc_StateTwoFaSetupFailed"));
                                                                  }
                                                              });
                    }).detach();
    }

    void App::ConfirmTwoFaSetup()
    {
        const auto token = m_twoFaSetupToken;
        const auto code = std::wstring(m_accountViewModel.TwoFaSetupCode());
        if (token.empty())
        {
            m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateTwoFaSetupFirst")); return;
        }
        RunAccountAction(L"Acc_StateConfirmingTwoFa", L"Acc_StateTwoFaEnabled",
                         [token, code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmTwoFaSetup(token, code);
                         });
    }

    void App::RemoveTwoFa()
    {
        const auto password = std::wstring(m_accountViewModel.TwoFaPassword());
        RunAccountAction(L"Acc_StateRemovingTwoFa", L"Acc_StateTwoFaRemoved",
                         [password](::Osmium::Core::AccountService& account)
                         {
                             return account.RemoveTwoFa(password);
                         });
    }

    void App::SendLoginKeyCreationCode()
    {
        const auto email = std::wstring(m_accountViewModel.LoginKeyConfirmEmail());
        RunAccountAction(L"Acc_StateSendingKeyCode", L"Acc_StateKeyCodeSent",
                         [email](::Osmium::Core::AccountService& account)
                         {
                             return account.StartCreateLoginKeySendCode(email);
                         });
    }

    void App::RefreshLoginKeys()
    {
        try
        {
            InitializeAccount();
        }
        catch (...)
        {
            m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateAccountUnavailable")); return;
        }
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        std::thread([weak = get_weak(), dispatcher]
                    {
                        int code{ ::Osmium::Core::OsmiumErrorCode::NetworkError };
                        std::vector<std::pair<std::wstring, std::wstring>> keys;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->GetLoginKeys();
                                code = result.code;
                                if (result.ok && result.data && result.data.ValueType() == winrt::Windows::Data::Json::JsonValueType::Object)
                                {
                                    const auto data = result.data.GetObject();
                                    if (data.HasKey(L"keys"))
                                        for (auto const& value : data.GetNamedArray(L"keys"))
                                        {
                                            if (value.ValueType() != winrt::Windows::Data::Json::JsonValueType::Object) continue;
                                            auto item = value.GetObject();
                                            std::wstring id(item.GetNamedString(L"id", L""));
                                            std::wstring name(item.GetNamedString(L"name", L""));
                                            name += L" · ";
                                            name += std::wstring(item.GetNamedString(L"key_prefix", L""));
                                            keys.emplace_back(std::move(id), std::move(name));
                                        }
                                }
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, keys = std::move(keys), code]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      app->m_accountViewModel.SelectedLoginKeys(nullptr);
                                                                      app->m_accountViewModel.LoginKeys().Clear();
                                                                      for (auto const& [id, name] : keys)
                                                                      {
                                                                          app->m_accountViewModel.LoginKeys().Append(winrt::Osmium::ViewModels::ListEntry{ winrt::hstring(id), winrt::hstring(name) });
                                                                      }
                                                                      if (keys.empty() && code != ::Osmium::Core::OsmiumErrorCode::Ok)
                                                                          app->m_accountViewModel.AccountSecurityStatus(LocalizationService::Format(L"Acc_StateKeyLoadFailedFmt", std::array{std::to_wstring(code)}));
                                                                  }
                                                              });
                    }).detach();
    }

    void App::CreateLoginKey()
    {
        const auto code = std::wstring(m_accountViewModel.LoginKeyCreateCode());
        const auto name = std::wstring(m_accountViewModel.LoginKeyCreateName());
        try
        {
            InitializeAccount();
        }
        catch (...)
        {
            m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateAccountUnavailable")); return;
        }
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateCreatingKey"));
        std::thread([weak = get_weak(), dispatcher, code, name]
                    {
                        bool ok{};
                        int error{ ::Osmium::Core::OsmiumErrorCode::NetworkError };
                        std::wstring key;
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->CreateLoginKey(code, name);
                                ok = result.ok;
                                error = result.code;
                                if (ok && result.data && result.data.ValueType() == winrt::Windows::Data::Json::JsonValueType::Object)
                                    key = std::wstring(result.data.GetObject().GetNamedString(L"login_key", L""));
                            }
                            catch (...)
                            {
                            }
                        }
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, error, key = std::move(key)]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      app->m_accountViewModel.NewLoginKeyValue(ok ? LocalizationService::Format(L"Acc_StateCopyKeyFmt", std::array{key}) : LocalizationService::Format(L"Acc_StateLoginKeyFailedFmt", std::array{std::to_wstring(error)}));
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? LocalizationService::GetString(L"Acc_StateKeyCreated") : LocalizationService::GetString(L"Acc_StateKeyCreateFailed"));
                                                                      if (ok) app->RefreshLoginKeys();
                                                                  }
                                                              });
                    }).detach();
    }

    void App::DeleteLoginKey()
    {
        auto item = m_accountViewModel.SelectedLoginKeys();
        if (!item) return;
        const auto id = std::wstring(item.Id());
        try
        {
            InitializeAccount();
        }
        catch (...)
        {
            m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateAccountUnavailable")); return;
        }
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateDeletingKey"));
        std::thread([weak = get_weak(), dispatcher, id]
                    {
                        bool ok{};
                        int code{ ::Osmium::Core::OsmiumErrorCode::NetworkError };
                        if (auto app = weak.get())
                        {
                            try
                            {
                                const auto result = app->m_account->DeleteLoginKey(id);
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
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? LocalizationService::GetString(L"Acc_StateKeyDeleted") : LocalizationService::Format(L"Acc_StateKeyDeleteFailedFmt", std::array{std::to_wstring(code)}));
                                                                      if (ok) app->RefreshLoginKeys();
                                                                  }
                                                              });
                    }).detach();
    }

    void App::RefreshNativeAccountStatus()
    {
        RunAccountAction(L"Acc_StateLoadingProfile", L"Acc_StateProfileRefreshed",
                         [](::Osmium::Core::AccountService& account)
                         {
                             return account.RefreshAccountStatus();
                         });
    }

    void App::SendEmailChangeCode()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring newEmail(m_accountViewModel.NewAccountEmail());
        RunAccountAction(L"Acc_StateSendingEmailCode", L"Acc_StateEmailCodeSent",
                         [password, newEmail](::Osmium::Core::AccountService& account)
                         {
                             return account.SendEmailChangeCode(password, account.Email(), newEmail);
                         });
    }

    void App::ConfirmEmailChange()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring newEmail(m_accountViewModel.NewAccountEmail());
        const std::wstring code(m_accountViewModel.EmailChangeCode());
        RunAccountAction(L"Acc_StateUpdatingEmail", L"Acc_StateEmailUpdated",
                         [password, newEmail, code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmEmailChange(password, newEmail, code);
                         });
    }

    void App::SendPasswordSetupCode()
    {
        const std::wstring email(m_accountViewModel.PasswordConfirmEmail());
        RunAccountAction(L"Acc_StateSendingPasswordCode", L"Acc_StatePasswordCodeSent",
                         [email](::Osmium::Core::AccountService& account)
                         {
                             return account.SendSetPasswordCode(email);
                         });
    }

    void App::ConfirmPasswordSetup()
    {
        const std::wstring code(m_accountViewModel.PasswordSetCode());
        const std::wstring password(m_accountViewModel.NewAccountPassword());
        RunAccountAction(L"Acc_StateSettingPassword", L"Acc_StatePasswordSet",
                         [code, password](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmSetPassword(code, password);
                         });
    }

    void App::SendRecoveryEmailCode()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring email(m_accountViewModel.RecoveryEmail());
        RunAccountAction(L"Acc_StateSendingRecoveryEmailCode", L"Acc_StateRecoveryEmailCodeSent",
                         [password, email](::Osmium::Core::AccountService& account)
                         {
                             return account.SendRecoveryEmailCode(password, account.Email(), email);
                         });
    }

    void App::ConfirmRecoveryEmail()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring email(m_accountViewModel.RecoveryEmail());
        const std::wstring code(m_accountViewModel.RecoveryEmailCode());
        RunAccountAction(L"Acc_StateSavingRecoveryEmail", L"Acc_StateRecoveryEmailSaved",
                         [password, email, code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmRecoveryEmail(password, email, code);
                         });
    }

    void App::RemoveRecoveryEmail()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring code(m_accountViewModel.RecoveryEmailCode());
        RunAccountAction(L"Acc_StateRemovingRecoveryEmail", L"Acc_StateRecoveryEmailRemoved",
                         [password, code](::Osmium::Core::AccountService& account)
                         {
                             return account.RemoveRecoveryEmail(password, code);
                         });
    }

    void App::SendAccountLockCode()
    {
        const std::wstring email(m_accountViewModel.ConfirmEmail());
        RunAccountAction(L"Acc_StateSendingLockCode", L"Acc_StateLockCodeSent",
                         [email](::Osmium::Core::AccountService& account)
                         {
                             return account.SendLockCode(email);
                         });
    }

    void App::LockAccount()
    {
        const std::wstring code(m_accountViewModel.AccountLockCode());
        RunAccountAction(L"Acc_StateLocking", L"Acc_StateLocked",
                         [code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmLock(code);
                         });
    }

    void App::UnlockAccount()
    {
        const std::wstring code(m_accountViewModel.AccountLockCode());
        RunAccountAction(L"Acc_StateUnlocking", L"Acc_StateUnlocked",
                         [code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmUnlock(code, L"primary");
                         });
    }

}
