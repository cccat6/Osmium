module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Windows.Data.Json;
import winrt.Osmium.ViewModels;
import Osmium.Core.AccountModels;
import Osmium.Core.AccountService;
import Osmium.Core.LocalizationService;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    namespace
    {
        struct HistoryPage final
        {
            std::vector<std::wstring> rows;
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
                if (value.ValueType() != JsonValueType::Object) continue;
                const JsonObject record = value.GetObject();
                page.rows.push_back(remote
                    ? HistoryText(record, L"started_at") + L" · " + HistoryText(record, L"local_device_name") + L" ↔ " + HistoryText(record, L"peer_device_name")
                    : HistoryText(record, L"created_at") + L" · " + HistoryText(record, L"device_name") + L" · " + HistoryText(record, L"ip"));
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
            pager.loading = false;
            if (!m_accountViewModel) return;
            (remote ? m_accountViewModel.RemoteHistory() : m_accountViewModel.LoginHistory()).Clear();
            m_accountViewModel.UpdateHistoryPaging(remote, false, false, false, L"");
        };
        reset(m_loginHistoryPager, false);
        reset(m_remoteHistoryPager, true);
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
            pager.loading = false;
            (remote ? m_accountViewModel.RemoteHistory() : m_accountViewModel.LoginHistory()).Clear();
        }
        if (pager.loading || (direction < 0 && pager.previous.empty()) || (direction > 0 && !pager.next)) co_return;
        const std::optional<std::wstring> cursor = direction < 0 ? pager.previous.back() :
            direction > 0 ? pager.next : std::nullopt;
        const std::uint64_t revision = ++pager.revision;
        pager.loading = true;
        m_accountViewModel.UpdateHistoryPaging(remote, true, !pager.previous.empty(), pager.next.has_value(),
            hstring{::Osmium::Core::LocalizationService::GetString(L"Ui_StateLoadingHistory")});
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
        current.loading = false;
        if (m_exiting) co_return;
        if (!m_account || m_account->UserId() != userId) { ResetAccountHistory(); co_return; }
        if (!page.ok)
        {
            const std::wstring status = AccountError(page.code, ::Osmium::Core::LocalizationService::GetString(
                remote ? L"Acc_TabRemoteHistory" : L"Acc_TabHistory") + L": ");
            m_accountViewModel.UpdateHistoryPaging(remote, false, !current.previous.empty(), current.next.has_value(), hstring{status});
            co_return;
        }
        if (direction == 0) current.previous.clear();
        else if (direction > 0) current.previous.push_back(current.current);
        else current.previous.pop_back();
        current.current = cursor;
        current.next = std::move(page.next);
        const auto rows = remote ? m_accountViewModel.RemoteHistory() : m_accountViewModel.LoginHistory();
        rows.Clear();
        for (const std::wstring& row : page.rows) rows.Append(hstring{row});
        const std::wstring status = page.rows.empty()
            ? ::Osmium::Core::LocalizationService::GetString(remote ? L"Acc_RemoteHistoryEmpty" : L"Acc_HistoryEmpty") : std::wstring{};
        m_accountViewModel.UpdateHistoryPaging(remote, false, !current.previous.empty(), current.next.has_value(), hstring{status});
    }
}
