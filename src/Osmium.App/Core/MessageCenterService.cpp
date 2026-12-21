module;

#include <windows.h>

#undef GetObject

module Osmium.Core.MessageCenterService;

import std;
import winrt.Windows.Data.Json;
import Osmium.Core.AccountService;
import Osmium.Core.LocalizationService;

namespace Osmium::Core
{
    namespace
    {
        using namespace winrt::Windows::Data::Json;

        std::wstring Text(JsonObject const& object, wchar_t const* key)
        {
            if (!object.HasKey(key)) return {};
            const IJsonValue value = object.GetNamedValue(key);
            return value.ValueType() == JsonValueType::String ? std::wstring(value.GetString()) : std::wstring{};
        }

        std::int64_t Number(JsonObject const& object, wchar_t const* key)
        {
            if (!object.HasKey(key)) return 0;
            const IJsonValue value = object.GetNamedValue(key);
            if (value.ValueType() != JsonValueType::Number) return 0;
            const double number = value.GetNumber();
            if (!std::isfinite(number) || std::trunc(number) != number ||
                number < -9007199254740991.0 || number > 9007199254740991.0) return 0;
            return static_cast<std::int64_t>(number);
        }

        bool Flag(JsonObject const& object, wchar_t const* key)
        {
            if (!object.HasKey(key)) return false;
            const IJsonValue value = object.GetNamedValue(key);
            return value.ValueType() == JsonValueType::Boolean && value.GetBoolean();
        }

        JsonArray Array(JsonObject const& object, wchar_t const* key)
        {
            if (!object.HasKey(key)) return nullptr;
            const IJsonValue value = object.GetNamedValue(key);
            return value.ValueType() == JsonValueType::Array ? value.GetArray() : nullptr;
        }

        JsonObject Object(JsonObject const& object, wchar_t const* key)
        {
            if (!object.HasKey(key)) return nullptr;
            const IJsonValue value = object.GetNamedValue(key);
            return value.ValueType() == JsonValueType::Object ? value.GetObject() : nullptr;
        }

        bool ValidId(std::int64_t id)
        {
            return id != 0 && id != std::numeric_limits<std::int64_t>::min();
        }

        std::optional<CenterReadProgress> ReadProgress(JsonObject const& object)
        {
            if (!object) return std::nullopt;
            const JsonArray ids = Array(object, L"ids");
            if (!ids || ids.Size() > 64) return std::nullopt;
            CenterReadProgress result;
            result.publicThrough = Number(object, L"publicThrough");
            result.privateThrough = Number(object, L"privateThrough");
            result.latestUnread = Number(object, L"latestUnreadId");
            result.latestUnreadShare = Number(object, L"latestUnreadShareId");
            if (result.publicThrough < 0 || result.privateThrough < 0 ||
                result.latestUnread < 0 || result.latestUnreadShare < 0) return std::nullopt;
            for (const IJsonValue& value : ids)
            {
                if (value.ValueType() != JsonValueType::Number) return std::nullopt;
                const double number = value.GetNumber();
                if (!std::isfinite(number) || std::trunc(number) != number || number == 0 ||
                    number < -9007199254740991.0 || number > 9007199254740991.0) return std::nullopt;
                result.ids.push_back(static_cast<std::int64_t>(number));
            }
            return result;
        }
    }

    std::wstring CenterMessage::LocalizedTitle() const
    {
        switch (kind)
        {
        case CenterMessageKind::Share: return LocalizationService::GetString(L"MessageCenter_ShareTitle");
        case CenterMessageKind::LayoutIconRejected: return LocalizationService::GetString(L"Layouts_IconRejectedTitle");
        case CenterMessageKind::AvatarRejected: return LocalizationService::GetString(L"Acc_AvatarReviewRejectedTitle");
        case CenterMessageKind::Standard: return title;
        }
        return title;
    }

    std::wstring CenterMessage::LocalizedPreview() const
    {
        switch (kind)
        {
        case CenterMessageKind::LayoutIconRejected: return LocalizationService::GetString(L"Layouts_IconRejectedBody");
        case CenterMessageKind::AvatarRejected: return LocalizationService::GetString(L"Acc_AvatarReviewRejectedBody");
        default: return preview;
        }
    }

    MessageCenterService::MessageCenterService(AccountService& account, std::filesystem::path dataDirectory)
        : m_account(account), m_path(std::move(dataDirectory) / L"message-center-read.json"),
          m_origin(account.ResolveServiceUrl(L"/"))
    {
        Load();
    }

    MessageCenterScope MessageCenterService::BeginScope()
    {
        const MessageCenterScope scope = m_account.GetMessageCenterScope();
        if (scope != m_scope)
        {
            m_scope = scope;
            m_messages.clear();
            m_deleted.clear();
            m_cursor.clear();
            m_latest = m_latestShare = 0;
            m_latestUnread = m_latestUnreadShare = 0;
            m_hasSnapshot = false;
            m_supportsReadSync = false;
        }
        return scope;
    }

    bool MessageCenterService::IsCurrent(MessageCenterScope const& scope) const
    {
        return scope == m_scope && scope == m_account.GetMessageCenterScope();
    }

    std::optional<CenterPage> MessageCenterService::FetchPage(MessageCenterScope const& scope,
        std::wstring_view cursor, bool chinese)
    {
        const AccountApiResult response = m_account.GetMessageCenterPage(scope,
            cursor.empty() ? std::nullopt : std::optional<std::wstring_view>(cursor), chinese);
        if (!response.ok || !response.data || response.data.ValueType() != JsonValueType::Object) return std::nullopt;
        const JsonObject data = response.data.GetObject();
        const JsonArray items = Array(data, L"items");
        if (!items) return std::nullopt;
        CenterPage page;
        page.latest = Number(data, L"latestId");
        page.latestShare = Number(data, L"latestShareId");
        page.readProgress = ReadProgress(Object(data, L"readState"));
        page.cursor = Text(data, L"nextCursor");
        if (page.cursor.empty())
        {
            const std::int64_t before = Number(data, L"nextBefore");
            if (before > 0) page.cursor = std::to_wstring(before);
        }
        for (const IJsonValue& item : items)
        {
            if (item.ValueType() != JsonValueType::Object) return std::nullopt;
            const JsonObject entry = item.GetObject();
            CenterMessage message;
            message.id = Number(entry, L"id");
            if (!ValidId(message.id)) return std::nullopt;
            message.publishedAt = Number(entry, L"publishedAt");
            message.title = Text(entry, L"title");
            message.preview = Text(entry, L"preview");
            message.accepted = Flag(entry, L"accepted");
            if (message.id < 0)
            {
                const std::wstring kind = Text(entry, L"kind");
                if (kind == L"layout_icon_rejected")
                {
                    message.kind = CenterMessageKind::LayoutIconRejected;
                    message.accepted = false;
                }
                else if (kind == L"avatar_rejected")
                {
                    message.kind = CenterMessageKind::AvatarRejected;
                    message.accepted = false;
                }
                else if (kind != L"login_ip")
                {
                    message.kind = CenterMessageKind::Share;
                    message.preview = Text(entry, L"layoutName");
                }
            }
            page.items.push_back(std::move(message));
        }
        return page;
    }

    std::optional<CenterDocument> MessageCenterService::FetchDocument(MessageCenterScope const& scope,
        std::int64_t id, bool chinese)
    {
        const AccountApiResult response = m_account.GetMessageCenterDocument(scope, id, chinese);
        if (!response.ok || !response.data || response.data.ValueType() != JsonValueType::Object) return std::nullopt;
        const JsonObject data = response.data.GetObject();
        CenterDocument document;
        document.id = Number(data, L"id");
        if (document.id != id) return std::nullopt;
        document.kind = Text(data, L"kind");
        document.layoutName = Text(data, L"layoutName");
        document.accepted = Flag(data, L"accepted");
        const JsonObject sender = Object(data, L"sender");
        if (sender)
        {
            document.hasSender = true;
            document.sender = Text(sender, L"username");
            document.senderEmail = Text(sender, L"email");
            std::wstring avatar = Text(sender, L"avatar");
            if (avatar.size() <= 92000) document.senderAvatar = std::move(avatar);
        }
        const bool rejected = document.kind == L"avatar_rejected" || document.kind == L"layout_icon_rejected";
        const bool privateDocument = document.hasSender || rejected || document.kind == L"login_ip";
        if ((id < 0) != privateDocument) return std::nullopt;
        const JsonArray blocks = Array(data, L"blocks");
        // Sender cards and rejection notices do not require body blocks.
        if (!blocks)
        {
            if (document.hasSender || rejected) return document;
            return std::nullopt;
        }
        for (const IJsonValue& blockValue : blocks)
        {
            if (blockValue.ValueType() != JsonValueType::Object) return std::nullopt;
            const JsonObject block = blockValue.GetObject();
            CenterBlock result;
            result.kind = Text(block, L"kind");
            result.marker = Text(block, L"marker");
            result.level = static_cast<int>(std::clamp<std::int64_t>(Number(block, L"level"), 0, 6));
            result.indent = static_cast<int>(std::clamp<std::int64_t>(Number(block, L"indent"), 0, 8));
            const JsonArray runs = Array(block, L"runs");
            if (!runs)
            {
                if (result.kind != L"rule") return std::nullopt;
                document.blocks.push_back(std::move(result));
                continue;
            }
            for (const IJsonValue& runValue : runs)
            {
                if (runValue.ValueType() != JsonValueType::Object) return std::nullopt;
                const JsonObject run = runValue.GetObject();
                result.runs.push_back({Text(run, L"text"), Text(run, L"link"), Text(run, L"image"),
                    Flag(run, L"bold"), Flag(run, L"italic"), Flag(run, L"code")});
            }
            document.blocks.push_back(std::move(result));
        }
        return document;
    }

    bool MessageCenterService::Delete(MessageCenterScope const& scope, std::int64_t id)
    {
        const AccountApiResult response = m_account.DeleteMessageCenterMessage(scope, id);
        if (!response.ok || !response.data || response.data.ValueType() != JsonValueType::Object) return false;
        const JsonObject data = response.data.GetObject();
        return Number(data, L"id") == id && Flag(data, L"deleted");
    }

    bool MessageCenterService::Forget(MessageCenterScope const& scope, std::int64_t id)
    {
        if (!ValidId(id) || !IsCurrent(scope) || !m_deleted.insert(id).second) return false;
        std::erase_if(m_messages, [id](const CenterMessage& message) { return message.id == id; });
        const std::int64_t magnitude = id < 0 ? -id : id;
        ReadState& state = State(id);
        const bool changed = state.ids.erase(magnitude) != 0;
        state.pendingIds.erase(magnitude);
        if (changed) Save();
        return true;
    }

    bool MessageCenterService::Removed(std::int64_t id) const
    {
        if (!ValidId(id)) return false;
        if (m_deleted.contains(id)) return true;
        if (!m_hasSnapshot || std::ranges::any_of(m_messages, [id](const CenterMessage& message) { return message.id == id; }))
            return false;
        if (m_cursor.empty()) return true;
        const std::int64_t magnitude = id < 0 ? -id : id;
        return std::ranges::any_of(m_messages, [id, magnitude](const CenterMessage& message)
        {
            if ((message.id < 0) != (id < 0) || !ValidId(message.id)) return false;
            return (message.id < 0 ? -message.id : message.id) < magnitude;
        });
    }

    CenterInboxChange MessageCenterService::ApplyInboxChange(MessageCenterScope const& scope, JsonObject const& message)
    {
        if (!message || !IsCurrent(scope)) return CenterInboxChange::Ignored;
        std::optional<std::wstring> recipient;
        if (message.HasKey(L"recipient"))
        {
            const IJsonValue value = message.GetNamedValue(L"recipient");
            if (value.ValueType() == JsonValueType::String) recipient = std::wstring(value.GetString());
        }
        if (recipient && (scope.userId.empty() || *recipient != scope.userId)) return CenterInboxChange::Ignored;
        if (recipient && m_hasSnapshot)
        {
            const std::optional<CenterReadProgress> progress = ReadProgress(Object(message, L"readState"));
            if (progress)
            {
                ApplyReadProgress(scope, {}, *progress);
                return CenterInboxChange::ReadProgress;
            }
        }
        if (message.HasKey(L"deletedId"))
        {
            const IJsonValue value = message.GetNamedValue(L"deletedId");
            if (value.ValueType() == JsonValueType::Number)
            {
                const std::int64_t id = Number(message, L"deletedId");
                if (!recipient || !Forget(scope, id)) return CenterInboxChange::Ignored;
                return CenterInboxChange::Deleted;
            }
        }
        return CenterInboxChange::Refresh;
    }

    void MessageCenterService::ApplyPage(MessageCenterScope const& scope, CenterPage page, bool append, bool acknowledge)
    {
        if (!IsCurrent(scope)) return;
        if (!append) m_messages.clear();
        for (CenterMessage& item : page.items)
        {
            if (m_deleted.contains(item.id)) continue;
            if (std::ranges::none_of(m_messages, [&](const CenterMessage& existing) { return existing.id == item.id; }))
                m_messages.push_back(std::move(item));
        }
        if (!append)
        {
            m_latest = page.latest;
            m_latestShare = page.latestShare;
            if (page.readProgress && !scope.userId.empty()) ApplyReadProgress(scope, {}, *page.readProgress);
        }
        m_cursor = std::move(page.cursor);
        ReadState& publicState = State(1);
        ReadState& privateState = State(-1);
        if (acknowledge && (publicState.seen < m_latest || privateState.seen < m_latestShare))
        {
            publicState.seen = std::max(publicState.seen, m_latest);
            privateState.seen = std::max(privateState.seen, m_latestShare);
            Save();
        }
    }

    std::wstring MessageCenterService::StateKey(bool privateMessages) const
    {
        if (m_scope.userId.empty()) return m_origin;
        return m_origin + (privateMessages ? L"#shares/" : L"#public/") + m_scope.userId;
    }

    MessageCenterService::ReadState& MessageCenterService::State(std::int64_t id)
    {
        return m_states[StateKey(id < 0)];
    }

    MessageCenterService::ReadState const& MessageCenterService::State(std::int64_t id) const
    {
        static const ReadState empty;
        const auto found = m_states.find(StateKey(id < 0));
        return found == m_states.end() ? empty : found->second;
    }

    bool MessageCenterService::IsUnread(std::int64_t id) const
    {
        if (!ValidId(id) || m_deleted.contains(id)) return false;
        const std::int64_t magnitude = id < 0 ? -id : id;
        const ReadState& state = State(id);
        return magnitude > state.through && !state.ids.contains(magnitude);
    }

    bool MessageCenterService::HasUnreadAfter(std::int64_t publicSeen, std::int64_t privateSeen) const
    {
        if (m_supportsReadSync &&
            ((m_latestUnread > publicSeen && IsUnread(m_latestUnread)) ||
             (m_latestUnreadShare > privateSeen && IsUnread(-m_latestUnreadShare)))) return true;

        // Older servers do not report the latest unread ID. A remaining page may
        // contain unread messages beyond the locally acknowledged position.
        if (!m_supportsReadSync && !m_cursor.empty() &&
            (m_latest > std::max(publicSeen, State(1).through) ||
             m_latestShare > std::max(privateSeen, State(-1).through))) return true;

        return std::ranges::any_of(m_messages, [&](const CenterMessage& message)
        {
            if (!ValidId(message.id)) return false;
            const std::int64_t magnitude = message.id < 0 ? -message.id : message.id;
            return magnitude > (message.id < 0 ? privateSeen : publicSeen) && IsUnread(message.id);
        });
    }

    bool MessageCenterService::HasUnread() const
    {
        return HasUnreadAfter(0, 0);
    }

    bool MessageCenterService::HasNew() const
    {
        return HasUnreadAfter(State(1).seen, State(-1).seen);
    }

    std::optional<CenterMessage> MessageCenterService::TakeNotification()
    {
        if (!IsCurrent(m_scope)) return std::nullopt;
        ReadState& publicState = State(1);
        ReadState& privateState = State(-1);
        std::optional<CenterMessage> notification;
        if (m_hasSnapshot)
        {
            const auto found = std::ranges::find_if(m_messages, [&](const CenterMessage& message)
            {
                const std::int64_t id = message.id < 0 ? -message.id : message.id;
                return id > State(message.id).notified && !message.accepted && IsUnread(message.id);
            });
            if (found != m_messages.end()) notification = *found;
        }
        m_hasSnapshot = true;
        if (m_latest > publicState.notified || m_latestShare > privateState.notified)
        {
            publicState.notified = std::max(publicState.notified, m_latest);
            privateState.notified = std::max(privateState.notified, m_latestShare);
            Save();
        }
        return notification;
    }

    void MessageCenterService::MarkRead(std::int64_t id)
    {
        if (!ValidId(id) || !IsCurrent(m_scope) || !IsUnread(id)) return;
        const std::int64_t magnitude = id < 0 ? -id : id;
        ReadState& state = State(id);
        state.ids.insert(magnitude);
        if (!m_scope.userId.empty()) state.pendingIds.insert(magnitude);
        Save();
    }

    void MessageCenterService::MarkAllRead()
    {
        if (!IsCurrent(m_scope)) return;
        const auto mark = [](ReadState& state, std::int64_t latest)
        {
            state.through = std::max(state.through, latest);
            state.seen = std::max(state.seen, latest);
            state.pendingThrough = std::max(state.pendingThrough, latest);
            state.ids.erase(state.ids.begin(), state.ids.upper_bound(state.through));
            state.pendingIds.erase(state.pendingIds.begin(), state.pendingIds.upper_bound(state.through));
        };
        mark(State(1), m_latest);
        mark(State(-1), m_latestShare);
        if (m_scope.userId.empty()) State(1).pendingThrough = 0;
        Save();
    }

    CenterReadBatch MessageCenterService::PendingReads() const
    {
        CenterReadBatch batch;
        if (m_scope.userId.empty() || !m_supportsReadSync) return batch;
        const ReadState& publicState = State(1);
        const ReadState& privateState = State(-1);
        batch.publicThrough = publicState.pendingThrough;
        batch.privateThrough = privateState.pendingThrough;
        for (const std::int64_t id : publicState.pendingIds)
        {
            if (batch.ids.size() == 64) break;
            batch.ids.push_back(id);
        }
        for (const std::int64_t id : privateState.pendingIds)
        {
            if (batch.ids.size() == 64) break;
            batch.ids.push_back(-id);
        }
        return batch;
    }

    std::optional<CenterReadProgress> MessageCenterService::SyncReads(MessageCenterScope const& scope, CenterReadBatch const& batch)
    {
        using namespace winrt::Windows::Data::Json;
        JsonObject body;
        body.Insert(L"publicThrough", JsonValue::CreateNumberValue(static_cast<double>(batch.publicThrough)));
        body.Insert(L"privateThrough", JsonValue::CreateNumberValue(static_cast<double>(batch.privateThrough)));
        JsonArray ids;
        for (const std::int64_t id : batch.ids) ids.Append(JsonValue::CreateNumberValue(static_cast<double>(id)));
        body.Insert(L"ids", ids);
        const AccountApiResult result = m_account.SyncMessageCenterReads(scope, body);
        if (!result.ok || !result.data || result.data.ValueType() != JsonValueType::Object) return std::nullopt;
        return ReadProgress(result.data.GetObject());
    }

    void MessageCenterService::ApplyReadProgress(MessageCenterScope const& scope, CenterReadBatch const& batch,
        CenterReadProgress const& progress)
    {
        if (!IsCurrent(scope) || scope.userId.empty()) return;
        m_supportsReadSync = true;
        ReadState& publicState = State(1);
        ReadState& privateState = State(-1);
        publicState.through = std::max(publicState.through, progress.publicThrough);
        privateState.through = std::max(privateState.through, progress.privateThrough);
        m_latestUnread = progress.latestUnread;
        m_latestUnreadShare = progress.latestUnreadShare;
        for (const std::int64_t id : progress.ids)
            if (!m_deleted.contains(id)) State(id).ids.insert(id < 0 ? -id : id);
        if (batch.publicThrough >= publicState.pendingThrough) publicState.pendingThrough = 0;
        if (batch.privateThrough >= privateState.pendingThrough) privateState.pendingThrough = 0;
        for (const std::int64_t id : batch.ids) State(id).pendingIds.erase(id < 0 ? -id : id);
        Save();
    }

    void MessageCenterService::Load()
    {
        std::ifstream stream(m_path, std::ios::binary);
        if (!stream) return;
        const std::string bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        JsonObject root{nullptr};
        if (!JsonObject::TryParse(winrt::to_hstring(bytes), root)) return;
        for (const auto& pair : root)
        {
            if (pair.Value().ValueType() != JsonValueType::Object) continue;
            const JsonObject value = pair.Value().GetObject();
            ReadState& state = m_states[std::wstring(pair.Key())];
            state.through = std::max<std::int64_t>(0, Number(value, L"through"));
            state.seen = std::max<std::int64_t>(0, Number(value, L"seen"));
            state.notified = std::max<std::int64_t>(0, Number(value, L"notified"));
            state.pendingThrough = std::max<std::int64_t>(0, Number(value, L"pendingThrough"));
            const JsonArray ids = Array(value, L"ids");
            if (!ids) continue;
            for (const IJsonValue& id : ids)
                if (id.ValueType() == JsonValueType::Number && id.GetNumber() > state.through &&
                    id.GetNumber() <= 9007199254740991.0 && std::trunc(id.GetNumber()) == id.GetNumber())
                    state.ids.insert(static_cast<std::int64_t>(id.GetNumber()));
            const JsonArray pending = Array(value, L"pendingIds");
            if (pending)
                for (const IJsonValue& id : pending)
                    if (id.ValueType() == JsonValueType::Number && id.GetNumber() > 0 &&
                        id.GetNumber() <= 9007199254740991.0 && std::trunc(id.GetNumber()) == id.GetNumber())
                        state.pendingIds.insert(static_cast<std::int64_t>(id.GetNumber()));
        }
    }

    void MessageCenterService::Save() const
    {
        JsonObject root;
        for (const auto& [key, state] : m_states)
        {
            JsonObject value;
            value.Insert(L"through", JsonValue::CreateNumberValue(static_cast<double>(state.through)));
            value.Insert(L"seen", JsonValue::CreateNumberValue(static_cast<double>(state.seen)));
            value.Insert(L"notified", JsonValue::CreateNumberValue(static_cast<double>(state.notified)));
            value.Insert(L"pendingThrough", JsonValue::CreateNumberValue(static_cast<double>(state.pendingThrough)));
            JsonArray ids;
            for (const std::int64_t id : state.ids) ids.Append(JsonValue::CreateNumberValue(static_cast<double>(id)));
            value.Insert(L"ids", ids);
            JsonArray pending;
            for (const std::int64_t id : state.pendingIds) pending.Append(JsonValue::CreateNumberValue(static_cast<double>(id)));
            value.Insert(L"pendingIds", pending);
            root.Insert(key, value);
        }
        const std::string bytes = winrt::to_string(root.Stringify());
        const std::filesystem::path temporary = m_path.wstring() + L".tmp";
        {
            std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
            stream.exceptions(std::ios::badbit | std::ios::failbit);
            stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            stream.close();
        }
        if (!MoveFileExW(temporary.c_str(), m_path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
    }
}
