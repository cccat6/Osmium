module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Osmium.ViewModels;
import winrt.Windows.Foundation.Collections;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import Osmium.Core.OsmiumSettings;
import Osmium.Core.DeviceIdentity;
import Osmium.Core.SettingsService;
import Osmium.Core.LocalizationService;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    void App::RefreshRecentSessions()
    {
        using ::Osmium::Core::DeviceIdentity;
        using ::Osmium::Core::RecentSessionRecord;
        using ::winrt::Osmium::ViewModels::RemoteDeviceEntry;
        const ::winrt::Windows::Foundation::Collections::IObservableVector<RemoteDeviceEntry> entries =
            m_remoteConnectViewModel.RecentSessions();
        const std::wstring localId = DeviceIdentity::NormalizeDeviceId(std::wstring_view(m_deviceId));
        std::set<std::wstring, std::less<>> accountIds;
        if (m_account && m_account->IsLoggedIn())
        {
            for (const RemoteDeviceEntry& device : m_remoteConnectViewModel.AccountDevices())
            {
                const std::wstring id = DeviceIdentity::NormalizeDeviceId(std::wstring_view(device.DeviceId()));
                if (!id.empty()) accountIds.insert(id);
            }
        }

        std::vector<const RecentSessionRecord*> visible;
        for (const RecentSessionRecord& session : m_settingsModel.RecentSessions)
        {
            const std::wstring id = DeviceIdentity::NormalizeDeviceId(session.DeviceId);
            if (id.empty() || id == localId || accountIds.contains(id)) continue;
            visible.push_back(&session);
        }

        bool unchanged = entries.Size() == visible.size();
        for (std::size_t i = 0; unchanged && i < visible.size(); ++i)
        {
            const RemoteDeviceEntry current = entries.GetAt(static_cast<std::uint32_t>(i));
            const RecentSessionRecord& session = *visible[i];
            unchanged = current.DeviceId() == session.DeviceId && current.DisplayText() == session.DisplayName() &&
                current.Name() == session.Remark.value_or(L"");
        }
        if (unchanged) return;

        const RemoteDeviceEntry selected = m_remoteConnectViewModel.SelectedRecentSession();
        const ::winrt::hstring selectedId = selected ? selected.DeviceId() : ::winrt::hstring{};
        std::vector<RemoteDeviceEntry> next;
        next.reserve(visible.size());
        RemoteDeviceEntry nextSelected{nullptr};
        for (const RecentSessionRecord* session : visible)
        {
            RemoteDeviceEntry entry{session->DeviceId, session->DisplayName(), session->Remark.value_or(L""), false};
            if (entry.DeviceId() == selectedId) nextSelected = entry;
            next.push_back(std::move(entry));
        }
        m_remoteConnectViewModel.SelectedRecentSession(nullptr);
        entries.ReplaceAll(next);
        if (nextSelected) m_remoteConnectViewModel.SelectedRecentSession(nextSelected);
    }

    void App::RememberRemoteSession(std::wstring const& id)
    {
        try
        {
            const ::Osmium::Core::SettingsService service(::Osmium::Core::ExecutableDirectory());
            auto preferences = service.ReadSettings();
            auto& sessions = preferences.RecentSessions;
            auto it = std::ranges::find(sessions, id, &::Osmium::Core::RecentSessionRecord::DeviceId);
            ::Osmium::Core::RecentSessionRecord entry;
            if (it != sessions.end())
            {
                entry = std::move(*it); sessions.erase(it);
            }
            entry.DeviceId = id;
            entry.LastConnectedAt = winrt::clock::now();
            for (auto const& device : m_remoteConnectViewModel.AccountDevices())
            {
                const auto deviceName = device.Name();
                const std::wstring_view alias(deviceName.c_str(), deviceName.size());
                if (device.DeviceId() == id && alias.find_first_not_of(L" \t\r\n") != std::wstring_view::npos)
                {
                    entry.Alias.assign(alias);
                    break;
                }
            }
            sessions.insert(sessions.begin(), std::move(entry));
            // Match the legacy SettingsService cap; ordering is most-recent first.
            // 最近连接只保留 12 条，保持旧设置的容量语义。
            if (sessions.size() > 12) sessions.resize(12);
            service.SaveSettings(preferences);
            m_settingsModel.RecentSessions = std::move(sessions);
            RefreshRecentSessions();
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not save recent sessions: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
    }

    void App::ModifyRecentSessions(winrt::hstring const& action, winrt::hstring const& deviceId, winrt::hstring const& remark)
    {
        try
        {
            const ::Osmium::Core::SettingsService service(::Osmium::Core::ExecutableDirectory());
            auto preferences = service.ReadSettings();
            auto& sessions = preferences.RecentSessions;
            if (action == L"ClearRecent") sessions.clear();
            else if (action == L"RemoveRecent")
            {
                if (std::erase_if(sessions, [&](auto const& entry)
                                  {
                                      return entry.DeviceId == std::wstring_view(deviceId);
                                  }) == 0) return;
            }
            else if (action == L"RenameRecent")
            {
                const std::wstring id(deviceId);
                auto it = std::ranges::find(sessions, id, &::Osmium::Core::RecentSessionRecord::DeviceId);
                if (it == sessions.end()) return;
                const std::wstring_view raw(remark);
                const auto first = raw.find_first_not_of(L" \t\r\n");
                const auto last = raw.find_last_not_of(L" \t\r\n");
                it->Remark = first == std::wstring_view::npos ? std::nullopt :
                    std::optional<std::wstring>(raw.substr(first, last - first + 1));
            }
            else return;
            service.SaveSettings(preferences);
            m_settingsModel.RecentSessions = std::move(sessions);
            RefreshRecentSessions();
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not save recent sessions: " + ::winrt::to_string(error.message()));
            m_remoteConnectViewModel.Status(::Osmium::Core::LocalizationService::GetString(L"Ui_StateRecentSaveFailed"));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
            m_remoteConnectViewModel.Status(::Osmium::Core::LocalizationService::GetString(L"Ui_StateRecentSaveFailed"));
        }
    }

    winrt::fire_and_forget App::EditRecentRemark(winrt::hstring deviceId)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || !m_window || deviceId.empty()) co_return;
        std::wstring label;
        std::wstring remark;
        {
            const std::wstring id(deviceId);
            const auto entry = std::ranges::find(m_settingsModel.RecentSessions, id, &::Osmium::Core::RecentSessionRecord::DeviceId);
            if (entry == m_settingsModel.RecentSessions.end()) co_return;
            label = entry->Alias.empty() ? entry->FormattedId() : entry->Alias;
            remark = entry->Remark.value_or(L"");
        }
        try
        {
            using namespace ::winrt::Microsoft::UI::Xaml;
            using namespace ::winrt::Microsoft::UI::Xaml::Controls;
            const FrameworkElement content = m_window.Content().try_as<FrameworkElement>();
            if (!content || !content.XamlRoot()) co_return;
            const ::winrt::Osmium::ViewModels::DeviceRenameDialogViewModel viewModel{
                hstring{label}, hstring{remark}, hstring{}};
            ContentDialog dialog;
            dialog.XamlRoot(content.XamlRoot());
            dialog.RequestedTheme(content.ActualTheme());
            dialog.Title(box_value(hstring{::Osmium::Core::LocalizationService::GetString(L"Assist_RecentRemark")}));
            dialog.PrimaryButtonText(hstring{::Osmium::Core::LocalizationService::GetString(L"Acc_SaveBtn")});
            dialog.CloseButtonText(hstring{::Osmium::Core::LocalizationService::GetString(L"Dialog_Cancel")});
            dialog.DefaultButton(ContentDialogButton::Primary);
            dialog.Content(viewModel);
            dialog.ContentTemplate(Application::Current().Resources().Lookup(box_value(L"RecentRemarkDialogContentTemplate")).as<DataTemplate>());
            if (co_await dialog.ShowAsync() == ContentDialogResult::Primary && !m_exiting)
                ModifyRecentSessions(L"RenameRecent", deviceId, viewModel.CustomName());
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not edit the recent label: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
    }

}
