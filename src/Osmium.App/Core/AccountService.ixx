export module Osmium.Core.AccountService;

import std;
import winrt.Windows.Data.Json;
import Osmium.Core.AccountHttpClient;
import Osmium.Core.AccountModels;
import Osmium.Core.SettingsService;

export namespace Osmium::Core
{
    struct AgreementDocument final
    {
        std::wstring id, hash;
    };

    struct AgreementManifest final
    {
        std::array<AgreementDocument, 4> documents;
        bool IsValid() const noexcept;
    };

    struct MessageCenterScope final
    {
        std::wstring userId;
        std::uint64_t revision{};
        bool operator==(MessageCenterScope const&) const = default;
    };

    struct AvatarReview final
    {
        std::wstring id, state;
        std::int64_t elapsedAtReceipt{};
        std::chrono::steady_clock::time_point received{};

        bool Pending() const noexcept { return state == L"pending"; }
        std::int64_t ElapsedMilliseconds() const noexcept
        {
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - received).count();
            return std::clamp<std::int64_t>(elapsedAtReceipt + elapsed, 0, 359999000);
        }
    };

    class AccountService final
    {
    public:
        // One real observer keeps signaling authentication in step with token rotations made by account API calls.
        using LtokenChangedHandler = std::function<void(std::wstring_view)>;

        explicit AccountService(SettingsService const& settings);
        std::optional<AgreementManifest> GetAgreements() const;
        void SetAgreementConsent(std::optional<AgreementManifest> manifest);
        bool HasAgreementConsent() const;
        MessageCenterScope GetMessageCenterScope() const;
        AccountApiResult GetMessageCenterPage(MessageCenterScope const& scope, std::optional<std::wstring_view> cursor,
            bool chinese);
        AccountApiResult GetMessageCenterDocument(MessageCenterScope const& scope, std::int64_t id, bool chinese);
        AccountApiResult DeleteMessageCenterMessage(MessageCenterScope const& scope, std::int64_t id);
        AccountApiResult SyncMessageCenterReads(MessageCenterScope const& scope,
            winrt::Windows::Data::Json::JsonObject const& body);
        AccountApiResult Login(std::wstring_view email, std::wstring_view password);
        AccountApiResult GetRegistrationConfig();
        static std::wstring GenerateUsername();
        AccountApiResult SendRegistrationCode(std::wstring_view email);
        AccountApiResult ConfirmRegistration(std::wstring_view email, std::wstring_view username,
            std::wstring_view password, std::wstring_view code);
        AccountApiResult LookupAccountRecovery(std::wstring_view email);
        AccountApiResult SendPasswordResetCode(std::wstring_view recoveryToken, std::wstring_view channel,
            std::wstring_view confirmEmail);
        AccountApiResult ConfirmPasswordReset(std::wstring_view recoveryToken, std::wstring_view channel,
            std::wstring_view confirmEmail, std::wstring_view code, std::wstring_view newPassword);
        AccountApiResult SendRecoveryLoginCode(std::wstring_view recoveryToken, std::wstring_view confirmEmail);
        AccountApiResult ConfirmRecoveryLogin(std::wstring_view recoveryToken, std::wstring_view confirmEmail,
            std::wstring_view code);
        std::wstring ResolveServiceUrl(std::wstring_view url) const;
        AccountApiResult PollChallenge(std::wstring_view pollUrl, std::wstring_view challengeSecret);
        bool ApplyChallengeLoginSession(AccountApiResult const& result);
        AccountApiResult CreateQrLogin();
        AccountApiResult PollQrLoginStatus(std::wstring_view pollPath, std::wstring_view pollSecret);
        AccountApiResult CancelQrLogin(std::wstring_view qrId, std::wstring_view pollSecret);
        bool ApplyQrLoginSession(winrt::Windows::Data::Json::JsonObject const& statusData);
        AccountApiResult GetOAuthProviders();
        AccountApiResult GetOAuthBindings();
        AccountApiResult StartOAuthLogin(std::wstring_view provider);
        AccountApiResult CancelOAuthLogin(std::wstring_view state, std::wstring_view pollSecret);
        AccountApiResult CompleteOAuthLogin(std::wstring_view provider);
        AccountApiResult CompleteOAuthBinding(std::wstring_view provider);
        AccountApiResult UnbindOAuthProvider(std::wstring_view provider);
        AccountApiResult PollOAuthStatus(std::wstring_view pollPath, std::wstring_view pollSecret);
        AccountApiResult LoginWithKey(std::wstring_view loginKey);
        AccountApiResult VerifyTwoFaLogin(std::wstring_view token, std::wstring_view code);
        AccountApiResult RefreshLtoken();
        bool IsLtokenExpiringSoon() const;
        AccountApiResult RefreshDevices();
        AccountApiResult RefreshAccountStatus();
        AccountApiResult LogoutRemote(bool revokeAll = false);
        void StageServiceSessionForElevation();
        AccountApiResult SendEmailChangeCode(std::wstring_view currentPassword,
            std::wstring_view currentEmail, std::wstring_view newEmail);
        AccountApiResult ConfirmEmailChange(std::wstring_view currentPassword,
            std::wstring_view newEmail, std::wstring_view code);
        AccountApiResult SendSetPasswordCode(std::wstring_view confirmEmail);
        AccountApiResult ConfirmSetPassword(std::wstring_view code, std::wstring_view newPassword);
        AccountApiResult SendRecoveryEmailCode(std::wstring_view password, std::wstring_view currentEmail,
            std::wstring_view recoveryEmail);
        AccountApiResult ConfirmRecoveryEmail(std::wstring_view password, std::wstring_view recoveryEmail,
            std::wstring_view code);
        AccountApiResult SendRemoveRecoveryEmailCode(std::wstring_view password, std::wstring_view confirmEmail);
        AccountApiResult RemoveRecoveryEmail(std::wstring_view password, std::wstring_view code);
        AccountApiResult SendLockCode(std::wstring_view confirmEmail);
        AccountApiResult ConfirmLock(std::wstring_view code);
        AccountApiResult SendUnlockCode(std::wstring_view confirmEmail, std::wstring_view channel);
        AccountApiResult ConfirmUnlock(std::wstring_view code, std::wstring_view channel);
        AccountApiResult RenameDevice(std::wstring_view deviceId, std::wstring_view customName);
        AccountApiResult UpdateDeviceAnnotations(std::wstring_view deviceId, std::wstring_view note,
            std::wstring_view tagColor, std::wstring_view userId);
        AccountApiResult RemoveDevice(std::wstring_view deviceId);
        AccountApiResult RequestDeviceUpdate(std::wstring_view deviceId);
        AccountApiResult UpdateProfile(std::optional<std::wstring_view> username, std::optional<std::wstring_view> avatarData);
        AccountApiResult DeleteAccount(std::wstring_view password);
        AccountApiResult GetDevicesPage(int offset = 0);
        AccountApiResult GetDevicesPage(int offset, AccountDevicesListData& page);
        std::wstring FormatFriendlyError(int code, unsigned statusCode = 0,
            std::optional<unsigned long long> retryAfterSeconds = std::nullopt) const;
        AccountApiResult GetLoginHistory(std::optional<std::wstring_view> cursor = std::nullopt);
        AccountApiResult GetRemoteHistory(std::optional<std::wstring_view> cursor = std::nullopt);
        AccountApiResult GetQuickLaunchApps();
        AccountApiResult AddQuickLaunchApp(std::wstring_view deviceId, std::wstring_view name,
            std::wstring_view executablePath, std::optional<std::wstring_view> iconData = std::nullopt);
        AccountApiResult DeleteQuickLaunchApp(std::wstring_view appId);
        AccountApiResult GetBlacklist();
        AccountApiResult RemoveBlacklistUser(std::wstring_view blockedUserId);
        AccountApiResult StartTwoFaSetup(std::wstring_view password);
        AccountApiResult ConfirmTwoFaSetup(std::wstring_view setupToken, std::wstring_view code);
        AccountApiResult RemoveTwoFa(std::wstring_view password);
        AccountApiResult GetLoginKeys();
        AccountApiResult StartCreateLoginKeySendCode(std::wstring_view confirmEmail);
        AccountApiResult CreateLoginKey(std::wstring_view code, std::wstring_view name);
        AccountApiResult DeleteLoginKey(std::wstring_view id);
        AccountApiResult GetTouchLayouts(std::optional<std::wstring_view> cursor = std::nullopt);
        AccountApiResult ChangeTouchLayout(std::int64_t revision, std::optional<winrt::Windows::Data::Json::JsonObject> layout,
            std::optional<std::wstring_view> removed);
        AccountApiResult GetLayoutExchange(std::wstring_view view, std::optional<std::wstring_view> cursor,
            std::optional<std::wstring_view> search, std::optional<std::wstring_view> game);
        AccountApiResult GetSharedTouchLayout(std::wstring_view view, std::wstring_view id);
        AccountApiResult GetTouchLayoutGames(std::optional<std::wstring_view> cursor, std::wstring_view search);
        AccountApiResult ImportTouchLayout(std::wstring_view view, std::wstring_view id);
        AccountApiResult DeletePublishedTouchLayout(std::wstring_view id);
        std::vector<AccountDevice> Devices() const;
        std::optional<AccountDevice> FindDevice(std::wstring_view deviceId) const;
        bool ApplyDeviceSync(winrt::Windows::Data::Json::JsonObject const& message);
        RemotePowerResult SendRemotePower(std::wstring_view deviceId, std::wstring_view action);
        void Logout();
        void HandleRemoteRevoked();
        void UpdateLocalIdentity(std::wstring deviceId, std::wstring deviceSecret);
        bool IsLoggedIn() const;
        // Session/profile snapshots are synchronized because token refresh and signaling revocation can run on worker threads.
        // 账户会话字段会被后台刷新/撤销流程修改，因此公开读取返回锁保护的值快照。
        bool IsLocked() const;
        bool IsProfileComplete() const;
        std::wstring Email() const;
        std::wstring Username() const;
        std::wstring AvatarData() const;
        std::optional<AvatarReview> GetAvatarReview() const;
        std::wstring UserId() const;
        std::wstring CurrentLtoken() const;
        bool HasEmail() const;
        bool HasPassword() const;
        bool TwoFaEnabled() const;
        std::wstring RecoveryEmail() const;
        void SetLtokenChangedHandler(LtokenChangedHandler handler);

    private:
        static std::optional<AvatarReview> ReadAvatarReview(winrt::Windows::Data::Json::JsonObject const& object);
        AccountApiResult SendMessageCenterRequest(MessageCenterScope const& scope, std::wstring_view path,
            std::optional<winrt::Windows::Data::Json::JsonObject> body = std::nullopt);
        AccountHttpResponse SendAgreementRequest(std::wstring_view path, std::wstring_view body, bool retryTransient);
        AccountApiResult SendAuthenticatedRequest(std::wstring_view method, std::wstring_view path,
            std::optional<winrt::Windows::Data::Json::JsonObject> body = std::nullopt);
        AccountApiResult EnsureLtoken();
        AccountApiResult RefreshLtokenCore();
        LocalProfile ProfileSnapshot() const;
        void NotifyLtokenChanged();
        void ClearSessionState(bool clearAccountDetails);
        void LoadPersistedSession();
        bool ApplyLoginSession(winrt::Windows::Data::Json::JsonObject const& loginData);
        void PersistSession();

        std::filesystem::path dataDirectory_;
        bool serviceHostMode_{};
        LocalProfile profile_;
        AccountHttpClient http_;
        mutable std::mutex agreementMutex_;
        std::optional<AgreementManifest> agreementConsent_;
        mutable std::mutex tokenMutex_;
        std::mutex ltokenRefreshMutex_;
        std::mutex ltokenChangedMutex_;
        LtokenChangedHandler ltokenChangedHandler_;
        std::uint64_t authSessionRevision_{};
        std::wstring userId_;
        std::wstring email_;
        std::wstring username_;
        mutable std::mutex devicesMutex_;
        std::vector<AccountDevice> devices_;
        std::uint64_t devicesRevision_{};
        std::wstring stoken_;
        std::wstring ltoken_;
        std::wstring recoveryEmail_;
        std::wstring avatarData_;
        std::optional<AvatarReview> avatarReview_;
        bool hasEmail_{true};
        bool hasRecoveryEmail_{};
        bool hasPassword_{true};
        bool twoFaEnabled_{};
        std::wstring accountStatus_{L"unknown"};
        bool locked_{};
        std::wstring lockedAt_;
        long long stokenExpiresAtUnix_{};
        long long ltokenExpiresAtUnix_{};
    };
}
