module;

#include "XamlWorkaround.h"
#include <wil/resource.h>
#include "UI/Xaml/Control/Dialog/AvatarCropContent.xaml.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Windows.Data.Json;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml;
import winrt.Windows.Graphics.Imaging;
import winrt.Microsoft.Windows.Storage.Pickers;
import winrt.Osmium.UI.Xaml.Control.Dialog;
import Osmium.Core.AvatarImage;
import winrt.Osmium.ViewModels;
import Osmium.Core.AccountModels;
import Osmium.Core.AccountService;
import Osmium.Core.QrCodeBitmap;
import Osmium.Core.LocalizationService;
import Osmium.Core.QuickLaunchHostService;

namespace winrt::Osmium::implementation
{
    using ::Osmium::Core::LocalizationService;
    ::winrt::fire_and_forget App::UpdateAccountProfile()
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || !m_account || !m_account->IsLoggedIn() || !m_accountViewModel.CanEditAccountProfile()) co_return;
        const std::wstring userId = m_account->UserId();
        const std::wstring username{m_accountViewModel.AccountUsername()};
        m_accountViewModel.SetProfileUpdating(true);
        m_accountViewModel.SetLocalizedAccountStatus(L"Ui_StateUpdatingProfile", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);

        const ::winrt::apartment_context uiThread;
        bool ok{};
        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
        unsigned status{};
        std::optional<unsigned long long> retryAfter;
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            if (m_account->IsLoggedIn() && m_account->UserId() == userId)
            {
                const ::Osmium::Core::AccountApiResult result = m_account->UpdateProfile(std::wstring_view(username), std::nullopt);
                ok = result.ok;
                code = result.code;
                status = result.httpStatusCode;
                retryAfter = result.retryAfterSeconds;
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
        if (m_exiting) co_return;
        m_accountViewModel.SetProfileUpdating(false);
        if (!m_account->IsLoggedIn() || m_account->UserId() != userId) co_return;
        using ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity;
        m_accountViewModel.SetAccountStatus(ok ? LocalizationService::GetString(L"Ui_StateProfileUpdated") :
            m_account->FormatFriendlyError(code, status, retryAfter), ok ? InfoBarSeverity::Success : InfoBarSeverity::Error);
        if (ok)
        {
            m_accountViewModel.AccountUsername(m_account->Username());
            m_accountViewModel.SetAvatarData(m_account->AvatarData());
            UpdateAvatarReview();
        }
    }

    void App::UpdateAvatarReview()
    {
        const std::optional<::Osmium::Core::AvatarReview> review =
            m_account && m_account->IsLoggedIn() ? m_account->GetAvatarReview() : std::nullopt;
        if (review && review->Pending())
        {
            if (m_avatarReviewId != review->id)
            {
                m_avatarReviewId = review->id;
                m_avatarReviewNextCheck = std::chrono::steady_clock::now() + std::chrono::seconds(15);
            }
            const std::int64_t seconds = review->ElapsedMilliseconds() / 1000;
            m_accountViewModel.SetAvatarReview(true, ::winrt::hstring{
                std::format(L"{:02}:{:02}", (seconds / 60) % 60, seconds % 60)});
            return;
        }

        const bool finished = !m_avatarReviewId.empty() && m_account && m_account->IsLoggedIn() &&
            (!review || review->id == m_avatarReviewId);
        m_avatarReviewId.clear();
        m_accountViewModel.SetAvatarReview(false, L"");
        if (finished)
        {
            const wchar_t* key = !review ? L"Acc_AvatarReviewUnavailable" :
                review->state == L"approved" ? L"Acc_AvatarReviewApproved" :
                review->state == L"rejected" ? L"Acc_AvatarReviewRejected" : L"Acc_AvatarReviewUnavailable";
            using ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity;
            m_accountViewModel.SetLocalizedAccountStatus(key,
                review && review->state == L"approved" ? InfoBarSeverity::Success : InfoBarSeverity::Warning);
        }
    }

    void App::TickAvatarReview()
    {
        if (m_avatarReviewId.empty()) return;
        UpdateAvatarReview();
        if (m_avatarReviewId.empty() || m_avatarReviewPolling ||
            std::chrono::steady_clock::now() < m_avatarReviewNextCheck || m_exiting) return;
        m_avatarReviewNextCheck = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        PollAvatarReview(m_account->UserId(), m_avatarReviewId);
    }

    winrt::fire_and_forget App::PollAvatarReview(std::wstring userId, std::wstring reviewId)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        m_avatarReviewPolling = true;
        const auto resetPolling = wil::scope_exit([this] { m_avatarReviewPolling = false; });
        const ::winrt::apartment_context uiThread;
        bool ok{};
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            if (m_account->IsLoggedIn() && m_account->UserId() == userId)
                ok = m_account->RefreshAccountStatus().ok;
        }
        catch (::winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn("Avatar review refresh failed: " + ::winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(std::string("Avatar review refresh failed: ") + error.what());
        }
        co_await uiThread;
        if (m_exiting || !m_account->IsLoggedIn() || m_account->UserId() != userId || m_avatarReviewId != reviewId) co_return;
        if (ok)
        {
            m_accountViewModel.SetAvatarData(m_account->AvatarData());
            UpdateAvatarReview();
        }
    }

    ::winrt::fire_and_forget App::PrepareAvatarCrop(
        ::winrt::Osmium::UI::Xaml::Control::Dialog::AvatarCropContent editor,
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog,
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialogButtonClickEventArgs args,
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialogButtonClickDeferral deferral)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        using Editor = ::winrt::Osmium::UI::Xaml::Control::Dialog::implementation::AvatarCropContent;
        const auto complete = wil::scope_exit([dialog, deferral]() noexcept
        {
            try { dialog.IsPrimaryButtonEnabled(true); }
            catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
            try { deferral.Complete(); }
            catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        });
        bool failed = false;
        try
        {
            dialog.IsPrimaryButtonEnabled(false);
            ::winrt::get_self<Editor>(editor)->SetEncodingError(L"");
            const ::winrt::hstring data = co_await editor.CreateAvatarAsync();
            dialog.Tag(::winrt::box_value(data));
            args.Cancel(false);
        }
        catch (const ::winrt::hresult_error& error)
        {
            failed = true;
            if (m_logging) m_logging->Warn("Avatar encoding failed: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            failed = true;
            if (m_logging) m_logging->Warn(error.what());
        }
        catch (...)
        {
            failed = true;
            OutputDebugStringW(L"Avatar encoding failed.\r\n");
        }
        if (failed)
        {
            try
            {
                ::winrt::get_self<Editor>(editor)->SetEncodingError(
                    ::winrt::hstring{LocalizationService::GetString(L"Acc_ErrInvalidAvatar")});
            }
            catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        }
    }

    winrt::fire_and_forget App::ChangeAccountAvatar()
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || m_accountAvatarEditing || !m_account || !m_account->IsLoggedIn() ||
            !m_accountViewModel.CanChangeAccountAvatar() || !m_window || m_overviewViewModel.IsHosting()) co_return;

        using namespace ::winrt::Microsoft::UI::Xaml;
        using namespace ::winrt::Microsoft::UI::Xaml::Controls;
        const FrameworkElement content = m_window.Content().try_as<FrameworkElement>();
        if (!content || !content.XamlRoot()) co_return;

        const std::wstring userId = m_account->UserId();
        m_accountAvatarEditing = true;
        const auto resetEditing = wil::scope_exit([this] { m_accountAvatarEditing = false; });
        try
        {
            ::winrt::Microsoft::Windows::Storage::Pickers::FileOpenPicker picker{m_window.AppWindow().Id()};
            for (wchar_t const* extension : {L".png", L".jpg", L".jpeg", L".webp", L".bmp"})
                picker.FileTypeFilter().Append(extension);
            const auto file = co_await picker.PickSingleFileAsync();
            if (!file || m_exiting || !m_account->IsLoggedIn() || m_account->UserId() != userId) co_return;

            const ::winrt::Windows::Graphics::Imaging::SoftwareBitmap bitmap =
                co_await ::Osmium::Core::LoadAvatarImageAsync(std::wstring(file.Path()));
            const ::winrt::Osmium::UI::Xaml::Control::Dialog::AvatarCropContent editor{};
            co_await editor.SetImageAsync(bitmap);
            if (m_exiting || !m_account->IsLoggedIn() || m_account->UserId() != userId) co_return;

            ContentDialog dialog;
            dialog.XamlRoot(content.XamlRoot());
            dialog.RequestedTheme(content.ActualTheme());
            dialog.Title(box_value(hstring{LocalizationService::GetString(L"Acc_AvatarCropTitle")}));
            dialog.PrimaryButtonText(hstring{LocalizationService::GetString(L"Acc_AvatarCropConfirmBtn")});
            dialog.CloseButtonText(hstring{LocalizationService::GetString(L"Dialog_Cancel")});
            dialog.DefaultButton(ContentDialogButton::Primary);
            dialog.Content(editor);
            dialog.PrimaryButtonClick([weak = get_weak(), editor](ContentDialog const& sender,
                ContentDialogButtonClickEventArgs const& args)
            {
                args.Cancel(true);
                if (const ::winrt::com_ptr<App> app = weak.get())
                    app->PrepareAvatarCrop(editor, sender, args, args.GetDeferral());
            });
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary) co_return;

            const hstring data = ::winrt::unbox_value<hstring>(dialog.Tag());
            if (m_exiting || !m_account->IsLoggedIn() || m_account->IsLocked() || m_account->UserId() != userId ||
                m_overviewViewModel.IsHosting()) co_return;
            const std::wstring avatar(data);
            const ::winrt::apartment_context uiThread;
            m_accountViewModel.SetLocalizedAccountStatus(L"Ui_StateUpdatingProfile", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
            bool ok{};
            int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
            unsigned httpStatus{};
            std::optional<unsigned long long> retryAfter;
            co_await ::winrt::resume_background();
            try
            {
                const WorkerApartment apartment;
                if (m_account->IsLoggedIn() && m_account->UserId() == userId)
                {
                    const ::Osmium::Core::AccountApiResult result = m_account->UpdateProfile(std::nullopt, std::wstring_view(avatar));
                    ok = result.ok;
                    code = result.code;
                    httpStatus = result.httpStatusCode;
                    retryAfter = result.retryAfterSeconds;
                }
            }
            catch (::winrt::hresult_error const& error)
            {
                if (m_logging) m_logging->Warn("Avatar update failed: " + ::winrt::to_string(error.message()));
            }
            catch (std::exception const& error)
            {
                if (m_logging) m_logging->Warn(std::string("Avatar update failed: ") + error.what());
            }
            co_await uiThread;
            if (!m_exiting && m_account->IsLoggedIn() && m_account->UserId() == userId)
            {
                if (ok)
                {
                    m_accountViewModel.SetAvatarData(m_account->AvatarData());
                    UpdateAvatarReview();
                }
                const std::optional<::Osmium::Core::AvatarReview> review = m_account->GetAvatarReview();
                if (!ok || !review || !review->Pending())
                    m_accountViewModel.SetAccountStatus(ok ? LocalizationService::GetString(L"Acc_MsgProfileUpdated") :
                        m_account->FormatFriendlyError(code, httpStatus, retryAfter),
                        ok ? ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success :
                        ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            }
        }
        catch (::winrt::hresult_error const& error)
        {
            if (!m_exiting) m_accountViewModel.SetLocalizedAccountStatus(L"Acc_ErrInvalidAvatar", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            if (m_logging) m_logging->Warn("Avatar editor failed: " + ::winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            if (!m_exiting) m_accountViewModel.SetLocalizedAccountStatus(L"Acc_ErrInvalidAvatar", ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Error);
            if (m_logging) m_logging->Warn(std::string("Avatar editor failed: ") + error.what());
        }
    }

    ::winrt::fire_and_forget App::DeleteAccount()
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || m_accountDeletionOpen || !m_account || !m_account->IsLoggedIn() ||
            m_overviewViewModel.IsHosting() || !m_window) co_return;

        using namespace ::winrt::Microsoft::UI::Xaml;
        using namespace ::winrt::Microsoft::UI::Xaml::Controls;
        const FrameworkElement content = m_window.Content().try_as<FrameworkElement>();
        if (!content || !content.XamlRoot()) co_return;
        const std::wstring userId = m_account->UserId();
        m_accountDeletionOpen = true;
        const auto reset = wil::scope_exit([this] { m_accountDeletionOpen = false; });
        try
        {
            ::winrt::Osmium::UI::Xaml::Control::TogglePasswordBox password{};
            password.Header(::winrt::hstring{LocalizationService::GetString(L"Acc_RowPassword")});
            password.PlaceholderText(::winrt::hstring{LocalizationService::GetString(L"Acc_PasswordPlaceholder")});
            TextBlock errorText;
            errorText.FontSize(12);
            errorText.TextWrapping(TextWrapping::Wrap);
            errorText.MaxWidth(380);
            errorText.Foreground(Application::Current().Resources().Lookup(::winrt::box_value(L"SystemFillColorCriticalBrush"))
                .as<::winrt::Microsoft::UI::Xaml::Media::Brush>());
            StackPanel panel;
            panel.Spacing(10);
            panel.MinWidth(340);
            panel.MaxWidth(400);
            panel.Children().Append(password);
            panel.Children().Append(errorText);

            ContentDialog dialog;
            dialog.XamlRoot(content.XamlRoot());
            dialog.RequestedTheme(content.ActualTheme());
            dialog.Title(::winrt::box_value(::winrt::hstring{LocalizationService::GetString(L"Acc_DeleteAccountBtn")}));
            dialog.PrimaryButtonText(::winrt::hstring{LocalizationService::GetString(L"Dialog_Ok")});
            dialog.CloseButtonText(::winrt::hstring{LocalizationService::GetString(L"Dialog_Cancel")});
            dialog.DefaultButton(ContentDialogButton::Close);
            dialog.Content(panel);
            dialog.PrimaryButtonClick([weak = get_weak(), password, errorText, userId](ContentDialog const& sender,
                ContentDialogButtonClickEventArgs const& args)
            {
                args.Cancel(true);
                if (const ::winrt::com_ptr<App> app = weak.get())
                {
                    const ::winrt::hstring value = password.Password();
                    if (!value.empty()) app->ConfirmDeleteAccount(sender, args, args.GetDeferral(), errorText, std::wstring(value), userId);
                    else errorText.Text(::winrt::hstring{LocalizationService::GetString(L"Acc_PasswordPlaceholder")});
                }
            });
            co_await dialog.ShowAsync();
            password.Password(L"");
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Account deletion dialog failed: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
    }

    ::winrt::fire_and_forget App::ConfirmDeleteAccount(
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialog dialog,
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialogButtonClickEventArgs args,
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialogButtonClickDeferral deferral,
        ::winrt::Microsoft::UI::Xaml::Controls::TextBlock errorText, std::wstring password, std::wstring userId)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        const ::winrt::apartment_context uiThread;
        bool ok{};
        int code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
        unsigned status{};
        std::optional<unsigned long long> retryAfter;
        dialog.IsPrimaryButtonEnabled(false);
        errorText.Text(L"");
        const bool allowed = !m_exiting && m_account && m_account->IsLoggedIn() &&
            m_account->UserId() == userId && !m_overviewViewModel.IsHosting();
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            if (allowed && m_account->IsLoggedIn() && m_account->UserId() == userId)
            {
                const ::Osmium::Core::AccountApiResult result = m_account->DeleteAccount(password);
                ok = result.ok;
                code = result.code;
                status = result.httpStatusCode;
                retryAfter = result.retryAfterSeconds;
            }
        }
        catch (const ::winrt::hresult_error&) { OutputDebugStringW(L"Account deletion failed.\r\n"); }
        catch (const std::exception&) { OutputDebugStringW(L"Account deletion failed.\r\n"); }
        try { co_await uiThread; }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            co_return;
        }
        const auto finish = wil::scope_exit([dialog, deferral]() noexcept
        {
            try { dialog.IsPrimaryButtonEnabled(true); }
            catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
            try { deferral.Complete(); }
            catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        });
        try
        {
            if (m_exiting) co_return;
            if (!ok)
            {
                errorText.Text(::winrt::hstring{m_account->FormatFriendlyError(code, status, retryAfter)});
                co_return;
            }
            args.Cancel(false);
            if (!m_account->IsLoggedIn())
            {
                PrepareAccountSignOut();
                m_quickLaunchSigningOut = false;
                ResetManagedDevicePage();
                m_accountViewModel.IsSignedIn(false);
                UpdateAccountSecurityState();
                m_accountViewModel.SetAvatarData(::winrt::hstring{});
                UpdateAvatarReview();
                UpdateQuickLaunchPolicy();
                if (m_window && m_window.SelectedSection() == L"Account") LoadAccountAgreements();
                m_accountViewModel.SetLocalizedAccountStatus(L"Acc_StateAccountDeleted",
                    ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Success);
            }
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception&) { OutputDebugStringW(L"Account deletion state refresh failed.\r\n"); }
    }

    void App::PrepareAccountSignOut()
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
    }

    void App::SignOut(bool revokeAll)
    {
        if (!m_account || !m_account->IsLoggedIn() || m_overviewViewModel.IsHosting()) return;
        PrepareAccountSignOut();
        RunAccountAction(L"Acc_StateSigningOut", L"Acc_StateSignedOut",
                         [revokeAll](::Osmium::Core::AccountService& account)
                         {
                             return account.LogoutRemote(revokeAll);
                         }, true);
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
        if (signingOut)
            m_accountViewModel.SetLocalizedAccountStatus(::winrt::hstring{progressKey}, ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity::Informational);
        else
            m_accountViewModel.AccountSecurityStatus(::winrt::hstring{LocalizationService::GetString(progressKey)});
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
                                                                      app->m_accountViewModel.SetAvatarData(::winrt::hstring{app->m_account->IsLoggedIn() ? app->m_account->AvatarData() : std::wstring{}});
                                                                      app->UpdateAvatarReview();
                                                                      app->UpdateAccountSecurityState();
                                                                      if (signingOut)
                                                                      {
                                                                          app->m_quickLaunchSigningOut = false;
                                                                          if (!app->m_account->IsLoggedIn()) app->ResetManagedDevicePage();
                                                                          app->m_accountViewModel.IsSignedIn(app->m_account->IsLoggedIn());
                                                                          if (!app->m_account->IsLoggedIn() && app->m_window.SelectedSection() == L"Account")
                                                                              app->LoadAccountAgreements();
                                                                      }
                                                                      app->UpdateQuickLaunchPolicy();
                                                                      if (signingOut)
                                                                      {
                                                                          using ::winrt::Microsoft::UI::Xaml::Controls::InfoBarSeverity;
                                                                          if (ok) app->m_accountViewModel.SetLocalizedAccountStatus(::winrt::hstring{resultKey}, InfoBarSeverity::Success);
                                                                          else app->m_accountViewModel.SetAccountStatus(::winrt::hstring{
                                                                              AccountError(code, LocalizationService::GetString(L"Acc_StateRequestFailedPrefix"))}, InfoBarSeverity::Error);
                                                                      }
                                                                      else app->m_accountViewModel.AccountSecurityStatus(::winrt::hstring{ok ? success :
                                                                          AccountError(code, LocalizationService::GetString(L"Acc_StateRequestFailedPrefix"))});
                                                                      if (ok && !signingOut)
                                                                      {
                                                                          const std::array details{
                                                                              success,
                                                                              LocalizationService::GetString(app->m_account->HasEmail() ? L"Acc_StateSet" : L"Acc_StateMissing"),
                                                                              LocalizationService::GetString(app->m_account->HasPassword() ? L"Acc_StateSet" : L"Acc_StateMissing"),
                                                                              LocalizationService::GetString(app->m_account->TwoFaEnabled() ? L"Acc_StateEnabled" : L"Acc_StateDisabled"),
                                                                              LocalizationService::GetString(app->m_account->RecoveryEmail().empty() ? L"Acc_StateNotSet" : L"Acc_StateSet")};
                                                                          app->m_accountViewModel.AccountSecurityStatus(::winrt::hstring{LocalizationService::Format(L"Acc_StateSecuritySummaryFmt", details)});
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
        const std::uint64_t revision = ++m_twoFaSetupRevision;
        const auto password = std::wstring(m_accountViewModel.TwoFaPassword());
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_StateStartingTwoFa"));
        std::thread([weak = get_weak(), dispatcher, password, revision]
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
                        if (dispatcher) dispatcher.TryEnqueue([weak, ok, code, revision, token = std::move(token), secret = std::move(secret), uri = std::move(uri)]
                                                              {
                                                                  if (auto app = weak.get())
                                                                  {
                                                                      if (revision != app->m_twoFaSetupRevision) return;
                                                                      app->m_twoFaSetupToken = token;
                                                                      app->m_accountViewModel.TwoFaQrSource(nullptr);
                                                                      if (ok && !uri.empty())
                                                                      {
                                                                          try
                                                                          {
                                                                              app->m_accountViewModel.TwoFaQrSource(::Osmium::Core::CreateQrCodeBitmap(uri, 352));
                                                                          }
                                                                          catch (::winrt::hresult_error const& error)
                                                                          {
                                                                              if (app->m_logging) app->m_logging->Warn("Could not render the authenticator QR code: " + ::winrt::to_string(error.message()));
                                                                          }
                                                                          catch (std::exception const& error)
                                                                          {
                                                                              if (app->m_logging) app->m_logging->Warn(std::string("Could not render the authenticator QR code: ") + error.what());
                                                                          }
                                                                      }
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

    void App::SendRemoveRecoveryEmailCode()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring email(m_accountViewModel.RecoveryRemovalConfirmEmail());
        RunAccountAction(L"Acc_StateSendingRecoveryEmailCode", L"Acc_StateRecoveryEmailCodeSent",
                         [password, email](::Osmium::Core::AccountService& account)
                         {
                             return account.SendRemoveRecoveryEmailCode(password, email);
                         });
    }

    void App::RemoveRecoveryEmail()
    {
        const std::wstring password(m_accountViewModel.CurrentAccountPassword());
        const std::wstring code(m_accountViewModel.RecoveryRemovalCode());
        RunAccountAction(L"Acc_StateRemovingRecoveryEmail", L"Acc_StateRecoveryEmailRemoved",
                         [password, code](::Osmium::Core::AccountService& account)
                         {
                             return account.RemoveRecoveryEmail(password, code);
                         });
    }

    winrt::fire_and_forget App::RefreshOAuthBindings()
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || !m_account || !m_account->IsLoggedIn()) co_return;
        const std::uint64_t revision = ++m_oauthBindingsRevision;
        const std::wstring userId = m_account->UserId();
        m_accountViewModel.SetOAuthBindings(0, 0, false);
        const ::winrt::apartment_context uiThread;
        int available{}, bound{};
        bool ok{};
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            const ::Osmium::Core::AccountApiResult result = m_account->GetOAuthBindings();
            if (result.ok && result.data && result.data.ValueType() == ::winrt::Windows::Data::Json::JsonValueType::Object)
            {
                const ::winrt::Windows::Data::Json::JsonObject data = result.data.GetObject();
                const ::winrt::Windows::Data::Json::JsonObject availableData = data.GetNamedObject(L"available");
                const ::winrt::Windows::Data::Json::JsonObject boundData = data.GetNamedObject(L"bound");
                constexpr std::array<wchar_t const*, 3> providers{L"google", L"qq", L"wechat"};
                for (std::size_t i = 0; i < providers.size(); ++i)
                {
                    if (availableData.GetNamedBoolean(providers[i], false)) available |= 1 << i;
                    if (boundData.GetNamedBoolean(providers[i], false)) bound |= 1 << i;
                }
                ok = true;
            }
        }
        catch (::winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn("Linked account refresh failed: " + ::winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(std::string("Linked account refresh failed: ") + error.what());
        }
        co_await uiThread;
        if (m_exiting || revision != m_oauthBindingsRevision || !m_account->IsLoggedIn() || m_account->UserId() != userId) co_return;
        m_accountViewModel.SetOAuthBindings(available, bound, ok);
        if (!ok) m_accountViewModel.AccountSecurityStatus(LocalizationService::GetString(L"Acc_OAuthBindingsLoadFailed"));
    }

    void App::UpdateAccountSecurityState()
    {
        const bool signedIn = m_account && m_account->IsLoggedIn();
        const bool twoFaEnabled = signedIn && m_account->TwoFaEnabled();
        if (!signedIn) ++m_oauthBindingsRevision;
        if (!signedIn || twoFaEnabled)
        {
            ++m_twoFaSetupRevision;
            m_twoFaSetupToken.clear();
        }
        m_accountViewModel.SetAccountSecurityState(signedIn && m_account->IsLocked(), signedIn && m_account->HasEmail(),
            signedIn && m_account->HasPassword(), signedIn && !m_account->RecoveryEmail().empty(),
            signedIn && m_account->IsProfileComplete(), m_overviewViewModel.IsHosting(), twoFaEnabled);
    }

    void App::SendAccountUnlockCode()
    {
        const std::wstring email(m_accountViewModel.AccountLockEmail());
        const std::wstring channel = m_accountViewModel.UnlockChannelIndex() == 1 ? L"recovery" : L"primary";
        RunAccountAction(L"Acc_StateSendingUnlockCode", L"Acc_StateUnlockCodeSent",
                         [email, channel](::Osmium::Core::AccountService& account)
                         {
                             return account.SendUnlockCode(email, channel);
                         });
    }

    void App::SendAccountLockCode()
    {
        const std::wstring email(m_accountViewModel.AccountLockEmail());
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
        const std::wstring channel = m_accountViewModel.UnlockChannelIndex() == 1 ? L"recovery" : L"primary";
        RunAccountAction(L"Acc_StateUnlocking", L"Acc_StateUnlocked",
                         [code, channel](::Osmium::Core::AccountService& account)
                         {
                             return account.ConfirmUnlock(code, channel);
                         });
    }

}
