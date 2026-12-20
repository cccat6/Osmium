module;

#include <windows.h>
#include <winhttp.h>

#undef GetObject

module Osmium.Core.MessageCenterService;

import std;
import winrt.Windows.Data.Json;
import winrt.Windows.Foundation;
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

        struct HttpHandleCloser final
        {
            void operator()(void* handle) const noexcept { if (handle) WinHttpCloseHandle(handle); }
        };
        using HttpHandle = std::unique_ptr<void, HttpHandleCloser>;

        bool SafeImageUri(winrt::Windows::Foundation::Uri const& uri)
        {
            return uri && uri.SchemeName() == L"https" && !uri.Host().empty() &&
                uri.UserName().empty() && uri.Password().empty() && uri.AbsoluteUri().size() <= 2048;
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
            m_cursor.clear();
            m_latest = m_latestShare = 0;
            m_latestUnread = m_latestUnreadShare = 0;
            m_hasSnapshot = false;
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
                    message.title = LocalizationService::GetString(L"Layouts_IconRejectedTitle");
                    message.preview = LocalizationService::GetString(L"Layouts_IconRejectedBody");
                }
                else if (kind == L"avatar_rejected")
                {
                    message.title = LocalizationService::GetString(L"Acc_AvatarReviewRejectedTitle");
                    message.preview = LocalizationService::GetString(L"Acc_AvatarReviewRejectedBody");
                }
                else if (kind != L"login_ip")
                {
                    message.title = LocalizationService::GetString(L"MessageCenter_ShareTitle");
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
            document.sender = Text(sender, L"username");
            if (document.sender.empty()) document.sender = Text(sender, L"email");
        }
        const JsonArray blocks = Array(data, L"blocks");
        if (!blocks) return std::nullopt;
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
            if (!runs) return std::nullopt;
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

    std::vector<std::uint8_t> MessageCenterService::FetchImage(std::wstring_view url, std::stop_token cancellation) const
    {
        constexpr std::size_t maxBytes = 16 * 1024 * 1024;
        if (url.size() > 2048 || !url.starts_with(L"https://") || cancellation.stop_requested()) return {};
        winrt::Windows::Foundation::Uri uri{winrt::hstring(url)};
        const HttpHandle session(WinHttpOpen(L"Osmium-MessageImages", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!session) return {};
        if (!WinHttpSetTimeouts(session.get(), 5000, 10000, 10000, 15000)) return {};
        for (int redirects = 0; redirects <= 3 && !cancellation.stop_requested(); ++redirects)
        {
            if (!SafeImageUri(uri)) return {};
            std::wstring address(uri.AbsoluteUri());
            if (const std::size_t fragment = address.find(L'#'); fragment != std::wstring::npos) address.resize(fragment);
            URL_COMPONENTS parts{};
            parts.dwStructSize = sizeof(parts);
            parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
            if (!WinHttpCrackUrl(address.c_str(), static_cast<DWORD>(address.size()), 0, &parts) ||
                parts.nScheme != INTERNET_SCHEME_HTTPS) return {};
            const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
            std::wstring path = parts.dwUrlPathLength ? std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) : L"/";
            if (parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
            const HttpHandle connection(WinHttpConnect(session.get(), host.c_str(), parts.nPort, 0));
            if (!connection) return {};
            const HttpHandle request(WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr,
                WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
            if (!request) return {};
            DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
            DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
            if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy)) ||
                !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) ||
                !WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
                !WinHttpReceiveResponse(request.get(), nullptr)) return {};
            DWORD status{}, size = sizeof(status);
            if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) return {};
            if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308)
            {
                size = 0;
                WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                    nullptr, &size, WINHTTP_NO_HEADER_INDEX);
                if (!size || size > 4096 * sizeof(wchar_t)) return {};
                std::wstring location(size / sizeof(wchar_t), L'\0');
                if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                    location.data(), &size, WINHTTP_NO_HEADER_INDEX)) return {};
                location.resize(size / sizeof(wchar_t));
                if (!location.empty() && location.back() == L'\0') location.pop_back();
                uri = uri.CombineUri(winrt::hstring(location));
                continue;
            }
            if (status < 200 || status >= 300) return {};
            std::vector<std::uint8_t> bytes;
            std::array<std::uint8_t, 16384> buffer{};
            while (!cancellation.stop_requested())
            {
                DWORD read{};
                if (!WinHttpReadData(request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &read)) return {};
                if (!read) return bytes;
                if (bytes.size() + read > maxBytes) return {};
                bytes.insert(bytes.end(), buffer.begin(), buffer.begin() + read);
            }
        }
        return {};
    }

    bool MessageCenterService::Delete(MessageCenterScope const& scope, std::int64_t id)
    {
        const AccountApiResult response = m_account.DeleteMessageCenterMessage(scope, id);
        if (!response.ok || !response.data || response.data.ValueType() != JsonValueType::Object) return false;
        const JsonObject data = response.data.GetObject();
        return Number(data, L"id") == id && Flag(data, L"deleted");
    }

    void MessageCenterService::ApplyPage(MessageCenterScope const& scope, CenterPage page, bool append, bool acknowledge)
    {
        if (!IsCurrent(scope)) return;
        if (!append) m_messages.clear();
        for (CenterMessage& item : page.items)
        {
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
        if (!ValidId(id)) return false;
        const std::int64_t magnitude = id < 0 ? -id : id;
        const ReadState& state = State(id);
        return magnitude > state.through && !state.ids.contains(magnitude);
    }

    bool MessageCenterService::HasUnread() const
    {
        if (m_latestUnread > 0 && IsUnread(m_latestUnread)) return true;
        if (m_latestUnreadShare > 0 && IsUnread(-m_latestUnreadShare)) return true;
        return std::ranges::any_of(m_messages, [&](const CenterMessage& message) { return IsUnread(message.id); });
    }

    bool MessageCenterService::HasNew() const
    {
        return m_latest > State(1).seen || m_latestShare > State(-1).seen;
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
        if (m_scope.userId.empty()) return batch;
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
        ReadState& publicState = State(1);
        ReadState& privateState = State(-1);
        publicState.through = std::max(publicState.through, progress.publicThrough);
        privateState.through = std::max(privateState.through, progress.privateThrough);
        m_latestUnread = progress.latestUnread;
        m_latestUnreadShare = progress.latestUnreadShare;
        for (const std::int64_t id : progress.ids) State(id).ids.insert(id < 0 ? -id : id);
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
