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
import Osmium.Core.QuickLaunchHostService;

namespace winrt::Osmium::implementation
{
    void App::SignOut()
    {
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
        RunAccountAction(L"Signing out…", L"Signed out",
                         [](::Osmium::Core::AccountService& account)
                         {
                             return account.LogoutRemote();
                         });
        m_accountViewModel.AccountStatus(L"Not signed in");
    }

    template<typename Operation>
    void App::RunAccountAction(std::wstring const& progress, std::wstring const& success, Operation&& operation)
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
        m_accountViewModel.AccountSecurityStatus(progress);
        std::thread([weak = get_weak(), dispatcher, success, operation = std::forward<Operation>(operation)]() mutable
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
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, code, success]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      if (success == L"Signed out")
                                                                      {
                                                                          app->m_quickLaunchSigningOut = false;
                                                                          app->m_accountViewModel.IsSignedIn(app->m_account->IsLoggedIn());
                                                                      }
                                                                      app->UpdateQuickLaunchPolicy();
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? success :
                                                                                                                    AccountError(code, L"Request failed with code "));
                                                                      if (ok)
                                                                      {
                                                                          app->m_accountViewModel.AccountSecurityStatus(success + L" · email " +
                                                                                                                        (app->m_account->HasEmail() ? L"set" : L"missing") + L" · password " +
                                                                                                                        (app->m_account->HasPassword() ? L"set" : L"missing") + L" · 2FA " +
                                                                                                                        (app->m_account->TwoFaEnabled() ? L"enabled" : L"disabled") + L" · recovery " +
                                                                                                                        (app->m_account->RecoveryEmail().empty() ? L"not set" : L"set"));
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
        m_accountViewModel.AccountSecurityStatus(L"Starting two-factor setup…");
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
                                                                      app->m_accountViewModel.TwoFaSetupInfo(ok ? L"Secret: " + secret + L"\n" + uri : L"2FA setup failed with code " + std::to_wstring(code));
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? L"Scan the authenticator URI and enter its current code." : L"Two-factor setup failed.");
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
            m_accountViewModel.AccountSecurityStatus(L"Start 2FA setup first."); return;
        }
        RunAccountAction(L"Confirming two-factor authentication…", L"Two-factor authentication enabled",
                         [token, code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmTwoFaSetup(token, code);
                         });
    }

    void App::RemoveTwoFa()
    {
        const auto password = std::wstring(m_accountViewModel.TwoFaPassword());
        RunAccountAction(L"Removing two-factor authentication…", L"Two-factor authentication removed",
                         [password](::Osmium::Core::AccountService& account)
                         {
                             return account.RemoveTwoFa(password);
                         });
    }

    void App::SendLoginKeyCreationCode()
    {
        const auto email = std::wstring(m_accountViewModel.LoginKeyConfirmEmail());
        RunAccountAction(L"Sending login-key code…", L"Login-key verification code sent",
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
            m_accountViewModel.AccountSecurityStatus(L"Could not initialize the account service."); return;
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
                                                                          app->m_accountViewModel.AccountSecurityStatus(L"Could not load login keys (" + std::to_wstring(code) + L")");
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
            m_accountViewModel.AccountSecurityStatus(L"Could not initialize the account service."); return;
        }
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(L"Creating login key…");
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
                                                                      app->m_accountViewModel.NewLoginKeyValue(ok ? L"Copy this key now: " + key : L"Login-key creation failed with code " + std::to_wstring(error));
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? L"Login key created." : L"Login-key creation failed.");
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
            m_accountViewModel.AccountSecurityStatus(L"Could not initialize the account service."); return;
        }
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(L"Deleting login key…");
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
                                                                      app->m_accountViewModel.AccountSecurityStatus(ok ? L"Login key deleted" : L"Login-key deletion failed (" + std::to_wstring(code) + L")");
                                                                      if (ok) app->RefreshLoginKeys();
                                                                  }
                                                              });
                    }).detach();
    }

    void App::RefreshNativeAccountStatus()
    {
        RunAccountAction(L"Loading account profile…", L"Account profile refreshed",
                         [](::Osmium::Core::AccountService& account)
                         {
                             return account.RefreshAccountStatus();
                         });
    }

    void App::SendEmailChangeCode()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring newEmail(m_accountViewModel.NewAccountEmail());
        RunAccountAction(L"Sending email verification code…", L"Email verification code sent",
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
        RunAccountAction(L"Updating account email…", L"Account email updated",
                         [password, newEmail, code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmEmailChange(password, newEmail, code);
                         });
    }

    void App::SendPasswordSetupCode()
    {
        const std::wstring email(m_accountViewModel.PasswordConfirmEmail());
        RunAccountAction(L"Sending password setup code…", L"Password setup code sent",
                         [email](::Osmium::Core::AccountService& account)
                         {
                             return account.SendSetPasswordCode(email);
                         });
    }

    void App::ConfirmPasswordSetup()
    {
        const std::wstring code(m_accountViewModel.PasswordSetCode());
        const std::wstring password(m_accountViewModel.NewAccountPassword());
        RunAccountAction(L"Setting account password…", L"Account password set",
                         [code, password](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmSetPassword(code, password);
                         });
    }

    void App::SendRecoveryEmailCode()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring email(m_accountViewModel.RecoveryEmail());
        RunAccountAction(L"Sending recovery email code…", L"Recovery email code sent",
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
        RunAccountAction(L"Saving recovery email…", L"Recovery email saved",
                         [password, email, code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmRecoveryEmail(password, email, code);
                         });
    }

    void App::RemoveRecoveryEmail()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring code(m_accountViewModel.RecoveryEmailCode());
        RunAccountAction(L"Removing recovery email…", L"Recovery email removed",
                         [password, code](::Osmium::Core::AccountService& account)
                         {
                             return account.RemoveRecoveryEmail(password, code);
                         });
    }

    void App::SendAccountLockCode()
    {
        const std::wstring email(m_accountViewModel.ConfirmEmail());
        RunAccountAction(L"Sending account lock code…", L"Account lock code sent",
                         [email](::Osmium::Core::AccountService& account)
                         {
                             return account.SendLockCode(email);
                         });
    }

    void App::LockAccount()
    {
        const std::wstring code(m_accountViewModel.AccountLockCode());
        RunAccountAction(L"Locking account…", L"Account locked",
                         [code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmLock(code);
                         });
    }

    void App::UnlockAccount()
    {
        const std::wstring code(m_accountViewModel.AccountLockCode());
        RunAccountAction(L"Unlocking account…", L"Account unlocked",
                         [code](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmUnlock(code, L"primary");
                         });
    }

}
