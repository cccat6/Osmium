module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Windows.Data.Json;
import winrt.Osmium.ViewModels;
import Osmium.Core.AccountModels;
import Osmium.Core.AccountService;
import Osmium.Core.DateTimeFormatting;
import Osmium.Core.DeviceIdentity;
import Osmium.Core.LocalizationService;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    namespace
    {
        using HistoryRecord = ::Osmium::Core::AccountHistoryRecord;

        struct HistoryPage final
        {
            std::vector<HistoryRecord> rows;
            std::optional<std::wstring> next;
            int code{::Osmium::Core::OsmiumErrorCode::InvalidResponse};
            bool ok{};
        };

        std::wstring HistoryText(::winrt::Windows::Data::Json::JsonObject const& object, wchar_t const* key)
        {
            using namespace ::winrt::Windows::Data::Json;
            if (!object.HasKey(key)) return {};
            const IJsonValue value = object.GetNamedValue(key);
            return value.ValueType() == JsonValueType::String ? std::wstring(value.GetString()) : std::wstring{};
        }

        bool HistoryFlag(::winrt::Windows::Data::Json::JsonObject const& object, wchar_t const* key)
        {
            using namespace ::winrt::Windows::Data::Json;
            if (!object.HasKey(key)) return false;
            const IJsonValue value = object.GetNamedValue(key);
            return value.ValueType() == JsonValueType::Boolean && value.GetBoolean();
        }

        std::int64_t HistoryDuration(::winrt::Windows::Data::Json::JsonObject const& object)
        {
            using namespace ::winrt::Windows::Data::Json;
            if (!object.HasKey(L"duration_sec")) return 0;
            const IJsonValue value = object.GetNamedValue(L"duration_sec");
            if (value.ValueType() != JsonValueType::Number) return 0;
            const double number = value.GetNumber();
            return std::isfinite(number) && number > 0 && number <= 9007199254740991.0
                ? static_cast<std::int64_t>(number) : 0;
        }

        std::wstring HistoryTime(std::wstring const& text, const std::chrono::time_zone* zone)
        {
            const auto parsed = ::Osmium::Core::ParseIsoTimestamp(text);
            if (!parsed || !zone) return text;
            try
            {
                return std::format(L"{:%Y-%m-%d %H:%M:%S}",
                    std::chrono::floor<std::chrono::seconds>(zone->to_local(::winrt::clock::to_sys(*parsed))));
            }
            catch (const std::exception&)
            {
                return text;
            }
        }

        std::wstring HistoryName(::Osmium::Core::AccountService& account, std::wstring const& id, std::wstring const& fallback)
        {
            const std::wstring normalizedId = ::Osmium::Core::DeviceIdentity::NormalizeDeviceId(id);
            if (account.IsLoggedIn() && !normalizedId.empty())
                if (const auto device = account.FindDevice(normalizedId); device && !device->deviceName.empty()) return device->deviceName;
            return fallback.empty() ? ::Osmium::Core::DeviceIdentity::FormatDeviceId(id) : fallback;
        }

        std::wstring HistoryDurationText(std::int64_t seconds)
        {
            using ::Osmium::Core::LocalizationService;
            const std::int64_t hours = seconds / 3600, minutes = seconds / 60 % 60, remainder = seconds % 60;
            if (hours > 0)
                return minutes > 0 ? LocalizationService::Format(L"Acc_WaitHoursMinsFmt", std::array{std::to_wstring(hours), std::to_wstring(minutes)})
                                   : LocalizationService::Format(L"Acc_WaitHoursFmt", std::array{std::to_wstring(hours)});
            if (minutes > 0)
                return remainder > 0 ? LocalizationService::Format(L"Acc_DurationMinsSecsFmt", std::array{std::to_wstring(minutes), std::to_wstring(remainder)})
                                     : LocalizationService::Format(L"Acc_WaitMinsFmt", std::array{std::to_wstring(minutes)});
            return LocalizationService::Format(L"Acc_WaitSecsFmt", std::array{std::to_wstring(remainder)});
        }

        ::winrt::Osmium::ViewModels::AccountHistoryEntry FormatHistoryRecord(
            const HistoryRecord& record, bool remote, ::Osmium::Core::AccountService& account, const std::chrono::time_zone* zone)
        {
            using ::Osmium::Core::LocalizationService;
            using ::Osmium::Core::DeviceIdentity;
            const std::wstring time = HistoryTime(record.time, zone);
            if (!remote)
            {
                const std::wstring title = HistoryName(account, record.id, record.name) + L" - " + DeviceIdentity::FormatDeviceId(record.id);
                std::wstring detail = time + L" - " + record.ip + L" - " + record.os;
                if (record.event == L"qr_login") detail += L" - " + LocalizationService::GetString(L"Acc_HistoryQrTag");
                else if (record.event == L"qr_login_external") detail += L" - " + LocalizationService::GetString(L"Acc_HistoryQrExtTag");
                else if (record.event == L"oauth_google") detail += L" - Google";
                else if (record.event == L"oauth_qq") detail += L" - QQ";
                else if (record.event == L"oauth_wechat") detail += L" - " + LocalizationService::GetString(L"Acc_OAuthWechatBtn");
                return {hstring{title}, hstring{}, hstring{detail}, false};
            }
            const std::wstring local = HistoryName(account, record.id, record.name);
            std::wstring peer = record.sameAccount ? HistoryName(account, record.peerId, record.peerName) : record.peerName;
            if (!record.sameAccount && !record.peerUser.empty()) peer = record.peerUser + L" - " + peer;
            const std::wstring title = record.host ? peer + L" → " + local : local + L" → " + peer;
            const std::wstring ids = record.host ? DeviceIdentity::FormatDeviceId(record.peerId) + L" → " + DeviceIdentity::FormatDeviceId(record.id)
                : DeviceIdentity::FormatDeviceId(record.id) + L" → " + DeviceIdentity::FormatDeviceId(record.peerId);
            std::wstring detail = LocalizationService::GetString(record.sameAccount ? L"Acc_RemoteRoleSameAccount" :
                record.host ? L"Acc_RemoteRoleHost" : L"Acc_RemoteRoleController");
            if (record.viewOnly) detail += L" - " + LocalizationService::GetString(L"Acc_RemoteViewOnlyTag");
            detail += L" - " + ids;
            std::wstring trailing = time;
            if (record.active) trailing += L" - " + LocalizationService::GetString(L"Acc_RemoteInProgress");
            else if (record.ended) trailing += L" - " + HistoryDurationText(record.duration);
            return {hstring{title}, hstring{detail}, hstring{trailing}, record.active};
        }

        HistoryPage ReadHistoryPage(::Osmium::Core::AccountService& account, bool remote,
                                    std::optional<std::wstring> const& cursor)
        {
            using namespace ::winrt::Windows::Data::Json;
            const std::optional<std::wstring_view> cursorView = cursor
                ? std::optional<std::wstring_view>{*cursor} : std::nullopt;
            const ::Osmium::Core::AccountApiResult result = remote ? account.GetRemoteHistory(cursorView) : account.GetLoginHistory(cursorView);
            HistoryPage page;
            page.code = result.ok ? ::Osmium::Core::OsmiumErrorCode::InvalidResponse : result.code;
            if (!result.ok || !result.data || result.data.ValueType() != JsonValueType::Object) return page;
            const JsonObject data = result.data.GetObject();
            if (!data.HasKey(L"records") || data.GetNamedValue(L"records").ValueType() != JsonValueType::Array) return page;
            for (const IJsonValue& value : data.GetNamedArray(L"records"))
            {
                if (page.rows.size() == 100) break;
                if (value.ValueType() != JsonValueType::Object) continue;
                const JsonObject record = value.GetObject();
                HistoryRecord row;
                row.id = HistoryText(record, remote ? L"local_device_id" : L"device_id");
                row.name = HistoryText(record, remote ? L"local_device_name" : L"device_name");
                row.time = HistoryText(record, remote ? L"started_at" : L"created_at");
                if (remote)
                {
                    row.peerId = HistoryText(record, L"peer_device_id");
                    row.peerName = HistoryText(record, L"peer_device_name");
                    row.peerUser = HistoryText(record, L"peer_user_name");
                    const std::wstring role = HistoryText(record, L"role");
                    row.host = std::ranges::equal(role, std::wstring_view{L"host"}, std::equal_to{}, [](wchar_t ch)
                    {
                        return ch >= L'A' && ch <= L'Z' ? static_cast<wchar_t>(ch + L'a' - L'A') : ch;
                    });
                    row.sameAccount = HistoryFlag(record, L"same_account");
                    row.viewOnly = HistoryFlag(record, L"view_only");
                    row.active = HistoryFlag(record, L"in_progress");
                    row.ended = !HistoryText(record, L"ended_at").empty();
                    row.duration = HistoryDuration(record);
                }
                else
                {
                    row.os = HistoryText(record, L"os_version");
                    row.ip = HistoryText(record, L"ip");
                    row.event = HistoryText(record, L"event_type");
                }
                page.rows.push_back(std::move(row));
            }
            std::wstring next = HistoryText(data, L"next_cursor");
            if (!next.empty() && next.size() <= 256) page.next = std::move(next);
            page.ok = true;
            return page;
        }
    }

    void App::ResetAccountHistory()
    {
        const auto reset = [this](AccountHistoryPager& pager, bool remote)
        {
            ++pager.revision;
            pager.userId.clear();
            pager.previous.clear();
            pager.current.reset();
            pager.next.reset();
            pager.records.clear();
            pager.display = AccountHistoryDisplay::None;
            pager.errorCode = 0;
            if (!m_accountViewModel) return;
            (remote ? m_accountViewModel.RemoteHistory() : m_accountViewModel.LoginHistory()).Clear();
            UpdateAccountHistoryPresentation(remote);
        };
        reset(m_loginHistoryPager, false);
        reset(m_remoteHistoryPager, true);
    }

    void App::RenderAccountHistoryRows(bool remote, std::span<const ::Osmium::Core::AccountHistoryRecord> records)
    {
        if (!m_accountViewModel || !m_account) return;
        const auto rows = remote ? m_accountViewModel.RemoteHistory() : m_accountViewModel.LoginHistory();
        const std::chrono::time_zone* zone = nullptr;
        try { zone = std::chrono::current_zone(); }
        catch (const std::exception& error) { if (m_logging) m_logging->Warn(error.what()); }
        std::vector<::winrt::Osmium::ViewModels::AccountHistoryEntry> formatted;
        formatted.reserve(records.size());
        for (const HistoryRecord& row : records) formatted.push_back(FormatHistoryRecord(row, remote, *m_account, zone));
        rows.ReplaceAll(formatted);
    }

    void App::RefreshAccountHistoryLanguage()
    {
        if (!m_account) return;
        const std::wstring userId = m_account->UserId();
        if ((!m_loginHistoryPager.userId.empty() && m_loginHistoryPager.userId != userId) ||
            (!m_remoteHistoryPager.userId.empty() && m_remoteHistoryPager.userId != userId))
        {
            ResetAccountHistory();
            return;
        }
        const auto refresh = [this](bool remote, const AccountHistoryPager& pager)
        {
            if (pager.records.empty()) return;
            try { RenderAccountHistoryRows(remote, pager.records); }
            catch (const ::winrt::hresult_error& error)
            {
                if (m_logging) m_logging->Warn("Could not refresh account history labels: " + ::winrt::to_string(error.message()));
            }
            catch (const std::exception& error)
            {
                if (m_logging) m_logging->Warn(error.what());
            }
        };
        refresh(false, m_loginHistoryPager);
        refresh(true, m_remoteHistoryPager);
    }

    void App::UpdateAccountHistoryPresentation(bool remote)
    {
        if (!m_accountViewModel) return;
        const AccountHistoryPager& pager = remote ? m_remoteHistoryPager : m_loginHistoryPager;
        using ::Osmium::Core::LocalizationService;
        std::wstring status;
        switch (pager.display)
        {
        case AccountHistoryDisplay::None: break;
        case AccountHistoryDisplay::Loading: status = LocalizationService::GetString(L"Ui_StateLoadingHistory"); break;
        case AccountHistoryDisplay::Empty:
            status = LocalizationService::GetString(remote ? L"Acc_RemoteHistoryEmpty" : L"Acc_HistoryEmpty");
            break;
        case AccountHistoryDisplay::Failed:
            status = AccountError(pager.errorCode, LocalizationService::GetString(
                remote ? L"Acc_TabRemoteHistory" : L"Acc_TabHistory") + L": ");
            break;
        }
        m_accountViewModel.UpdateHistoryPaging(remote, pager.display == AccountHistoryDisplay::Loading,
            !pager.previous.empty(), pager.next.has_value(), hstring{status});
    }

    void App::RefreshAccountHistory()
    {
        LoadAccountHistoryPage(false, 0);
        LoadAccountHistoryPage(true, 0);
    }

    winrt::fire_and_forget App::LoadAccountHistoryPage(bool remote, int direction)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || !m_accountViewModel || direction < -1 || direction > 1) co_return;
        try { InitializeAccount(); }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not initialize account history: " + ::winrt::to_string(error.message()));
            co_return;
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
            co_return;
        }
        if (!m_account) co_return;
        const std::wstring userId = m_account->UserId();
        if (userId.empty()) { ResetAccountHistory(); co_return; }
        AccountHistoryPager& pager = remote ? m_remoteHistoryPager : m_loginHistoryPager;
        if (pager.userId != userId)
        {
            ++pager.revision;
            pager.userId = userId;
            pager.previous.clear();
            pager.current.reset();
            pager.next.reset();
            pager.records.clear();
            pager.display = AccountHistoryDisplay::None;
            pager.errorCode = 0;
            (remote ? m_accountViewModel.RemoteHistory() : m_accountViewModel.LoginHistory()).Clear();
        }
        if (pager.display == AccountHistoryDisplay::Loading || (direction < 0 && pager.previous.empty()) ||
            (direction > 0 && !pager.next)) co_return;
        const std::optional<std::wstring> cursor = direction < 0 ? pager.previous.back() :
            direction > 0 ? pager.next : std::nullopt;
        const std::uint64_t revision = ++pager.revision;
        pager.display = AccountHistoryDisplay::Loading;
        UpdateAccountHistoryPresentation(remote);
        const ::winrt::apartment_context uiThread;
        HistoryPage page;
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            page = ReadHistoryPage(*m_account, remote, cursor);
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not read account history: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        try { co_await uiThread; }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW((L"Could not resume account history on the UI thread: " + std::wstring(error.message()) + L"\r\n").c_str());
            co_return;
        }
        AccountHistoryPager& current = remote ? m_remoteHistoryPager : m_loginHistoryPager;
        if (current.revision != revision) co_return;
        if (m_exiting) co_return;
        if (!m_account || m_account->UserId() != userId) { ResetAccountHistory(); co_return; }
        if (!page.ok)
        {
            current.display = AccountHistoryDisplay::Failed;
            current.errorCode = page.code;
            UpdateAccountHistoryPresentation(remote);
            co_return;
        }
        try
        {
            RenderAccountHistoryRows(remote, page.rows);
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not display account history: " + ::winrt::to_string(error.message()));
            current.display = AccountHistoryDisplay::Failed;
            current.errorCode = ::Osmium::Core::OsmiumErrorCode::InvalidResponse;
            UpdateAccountHistoryPresentation(remote);
            co_return;
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
            current.display = AccountHistoryDisplay::Failed;
            current.errorCode = ::Osmium::Core::OsmiumErrorCode::InvalidResponse;
            UpdateAccountHistoryPresentation(remote);
            co_return;
        }
        if (direction == 0) current.previous.clear();
        else if (direction > 0) current.previous.push_back(current.current);
        else current.previous.pop_back();
        current.current = cursor;
        current.next = std::move(page.next);
        current.records = std::move(page.rows);
        current.display = current.records.empty() ? AccountHistoryDisplay::Empty : AccountHistoryDisplay::None;
        current.errorCode = 0;
        UpdateAccountHistoryPresentation(remote);
    }
}
