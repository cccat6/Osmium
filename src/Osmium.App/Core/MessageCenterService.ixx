export module Osmium.Core.MessageCenterService;

import std;
import winrt.Windows.Data.Json;
import Osmium.Core.AccountService;

export namespace Osmium::Core
{
    enum class CenterMessageKind { Standard, Share, LayoutIconRejected, AvatarRejected };

    struct CenterMessage final
    {
        std::int64_t id{}, publishedAt{};
        std::wstring title, preview;
        CenterMessageKind kind{CenterMessageKind::Standard};
        bool accepted{};

        bool operator==(CenterMessage const&) const = default;
        std::wstring LocalizedTitle() const;
        std::wstring LocalizedPreview() const;
    };

    struct CenterReadProgress final
    {
        std::int64_t publicThrough{}, privateThrough{}, latestUnread{}, latestUnreadShare{};
        std::vector<std::int64_t> ids;
    };

    enum class CenterInboxChange { Ignored, ReadProgress, Deleted, Refresh };

    struct CenterReadBatch final
    {
        std::int64_t publicThrough{}, privateThrough{};
        std::vector<std::int64_t> ids;
        bool Empty() const noexcept { return !publicThrough && !privateThrough && ids.empty(); }
    };

    struct CenterPage final
    {
        std::vector<CenterMessage> items;
        std::wstring cursor;
        std::int64_t latest{}, latestShare{};
        std::optional<CenterReadProgress> readProgress;
    };

    struct CenterRun final
    {
        std::wstring text, link, image;
        bool bold{}, italic{}, code{};
    };

    struct CenterBlock final
    {
        std::wstring kind, marker;
        int level{}, indent{};
        std::vector<CenterRun> runs;
    };

    struct CenterDocument final
    {
        std::int64_t id{};
        std::wstring sender, senderEmail, senderAvatar, layoutName, kind;
        bool hasSender{};
        std::vector<CenterBlock> blocks;
        bool accepted{};
    };

    class MessageCenterService final
    {
    public:
        MessageCenterService(AccountService& account, std::filesystem::path dataDirectory);
        MessageCenterScope BeginScope();
        bool IsCurrent(MessageCenterScope const& scope) const;
        std::optional<CenterPage> FetchPage(MessageCenterScope const& scope, std::wstring_view cursor, bool chinese);
        std::optional<CenterDocument> FetchDocument(MessageCenterScope const& scope, std::int64_t id, bool chinese);
        bool Delete(MessageCenterScope const& scope, std::int64_t id);
        bool Forget(MessageCenterScope const& scope, std::int64_t id);
        bool Removed(std::int64_t id) const;
        CenterInboxChange ApplyInboxChange(MessageCenterScope const& scope,
            ::winrt::Windows::Data::Json::JsonObject const& message);
        void ApplyPage(MessageCenterScope const& scope, CenterPage page, bool append, bool acknowledge);
        std::span<CenterMessage const> Messages() const noexcept { return m_messages; }
        std::wstring const& Cursor() const noexcept { return m_cursor; }
        bool IsUnread(std::int64_t id) const;
        bool HasUnread() const;
        bool HasNew() const;
        std::optional<CenterMessage> TakeNotification();
        void MarkRead(std::int64_t id);
        void MarkAllRead();
        CenterReadBatch PendingReads() const;
        std::optional<CenterReadProgress> SyncReads(MessageCenterScope const& scope, CenterReadBatch const& batch);
        void ApplyReadProgress(MessageCenterScope const& scope, CenterReadBatch const& batch, CenterReadProgress const& progress);

    private:
        struct ReadState
        {
            std::int64_t through{}, seen{}, notified{}, pendingThrough{};
            std::set<std::int64_t> ids, pendingIds;
        };
        ReadState& State(std::int64_t id);
        ReadState const& State(std::int64_t id) const;
        void Load();
        void Save() const;
        std::wstring StateKey(bool privateMessages) const;
        bool HasUnreadAfter(std::int64_t publicSeen, std::int64_t privateSeen) const;
        AccountService& m_account;
        std::filesystem::path m_path;
        std::wstring m_origin, m_cursor;
        MessageCenterScope m_scope;
        std::vector<CenterMessage> m_messages;
        std::set<std::int64_t> m_deleted;
        std::map<std::wstring, ReadState> m_states;
        std::int64_t m_latest{}, m_latestShare{};
        std::int64_t m_latestUnread{}, m_latestUnreadShare{};
        bool m_hasSnapshot{}, m_supportsReadSync{};
    };
}
