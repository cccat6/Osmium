module;

#include "XamlWorkaround.h"
#include "UI/Xaml/View/Pages/PeerDevicePage.xaml.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Osmium.ViewModels;
import Osmium.Core.AccountModels;
import Osmium.Core.AccountService;
import Osmium.Core.AppVersionInfo;
import Osmium.Core.DeviceIdentity;
import Osmium.Core.DeviceWallpaperStore;
import Osmium.Core.Engine;
import Osmium.Core.LocalizationService;
import Osmium.Core.LoggingService;
import Osmium.Core.OsmiumSettings;
import Osmium.Core.RemoteSessionCoordinator;
import Osmium.Core.ServiceAutoStart;
import Osmium.Core.SettingsService;
import Osmium.Core.SignalingClient;
import Osmium.UI.Xaml.Services.DeviceSummaryFormatter;

namespace winrt::Osmium::implementation
{
    void App::RefreshDeviceSummary()
    {
        if (!m_engine || !m_overviewViewModel) return;
        try
        {
            m_overviewViewModel.Status(::Osmium::UI::Xaml::Services::FormatDeviceSummary(m_engine->ReadDeviceInventory()));
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not read local devices: " + ::winrt::to_string(error.message()));
            m_overviewViewModel.Status(::Osmium::Core::LocalizationService::GetString(L"DeviceSummary_ReadFailed"));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
            m_overviewViewModel.Status(::Osmium::Core::LocalizationService::GetString(L"DeviceSummary_ReadFailed"));
        }
    }

    void App::UpdateProfilePresentation(ProfileDisplayState state)
    {
        m_profileDisplayState = state;
        if (!m_overviewViewModel || state == ProfileDisplayState::Unknown) return;
        using ::Osmium::Core::LocalizationService;
        if (state == ProfileDisplayState::ReadFailed)
        {
            m_overviewViewModel.ProfileText(LocalizationService::GetString(L"Home_ProfileReadFailed"));
            return;
        }
        const std::array arguments{::Osmium::Core::AppVersionInfo::Current()};
        m_overviewViewModel.ProfileText(LocalizationService::Format(L"About_VersionFmt", arguments) + L" · " +
            ::Osmium::Core::AppVersionInfo::BuildIdentifier());
    }

    void App::ApplyAccountDeviceList(std::vector<::Osmium::Core::AccountDevice> const& devices)
    {
        using winrt::Osmium::ViewModels::RemoteDeviceEntry;
        const auto previous = m_remoteConnectViewModel.SelectedAccountDevice();
        const auto selectedId = previous ? previous.DeviceId() : winrt::hstring{};
        const auto targetId = m_remoteConnectViewModel.TargetDeviceId();
        const auto accessCode = m_remoteConnectViewModel.AccessCode();
        const auto renameName = m_remoteConnectViewModel.RenameName();
        auto entries = m_remoteConnectViewModel.AccountDevices();
        std::vector<RemoteDeviceEntry> next;
        RemoteDeviceEntry selected{ nullptr };
        next.reserve(devices.size());
        for (auto const& device : devices)
        {
            // Preserve the legacy card's detail order and show a dash when the server has no last-IP value.
            const auto status = ::Osmium::Core::LocalizationService::GetString(
                device.isBeingControlled ? L"Status_Streaming" : (device.online ? L"Status_Online" : L"Status_Offline"));
            const std::wstring_view lastIp(device.lastIp);
            const auto firstIpCharacter = lastIp.find_first_not_of(L" \t\r\n");
            const std::wstring_view ipText = firstIpCharacter == std::wstring_view::npos ? std::wstring_view{ L"-" } : lastIp;
            const auto detail = status + L" - " + device.osVersion + L" - " + std::wstring(ipText);
            const auto displayText = device.deviceName + L" - " +
                ::Osmium::Core::DeviceIdentity::FormatDeviceId(device.deviceId);
            auto entry = RemoteDeviceEntry(device.deviceId, displayText, device.deviceName, detail, device.online,
                                           device.isBeingControlled, device.tagColor);
            if (previous && entry.DeviceId() == selectedId) selected = entry;
            next.push_back(std::move(entry));
        }
        m_remoteConnectViewModel.SelectedAccountDevice(nullptr);
        entries.ReplaceAll(next);
        if (selected)
        {
            m_remoteConnectViewModel.SelectedAccountDevice(selected);
            m_remoteConnectViewModel.TargetDeviceId(targetId);
            m_remoteConnectViewModel.AccessCode(accessCode);
            m_remoteConnectViewModel.RenameName(previous.Name() == renameName ? selected.Name() : renameName);
        }
        m_overviewViewModel.EffectiveDeviceName(L"");
        m_overviewViewModel.DeviceNote(L"");
        if (m_account && m_account->IsLoggedIn() && !m_quickLaunchSigningOut)
        {
            for (auto const& device : devices)
            {
                if (device.deviceId == std::wstring_view(m_deviceId))
                {
                    m_overviewViewModel.EffectiveDeviceName(device.deviceName);
                    m_overviewViewModel.DeviceNote(device.note);
                    break;
                }
            }
        }
        RefreshRecentSessions();
        RefreshSidebarNavigation();
        RefreshPeerDetails();
        RefreshQuickLaunchEligibleHosts();
        UpdateQuickLaunchAppPresentation();
    }

    void App::RefreshSidebarNavigation()
    {
        if (!m_window || !m_remoteConnectViewModel) return;
        auto entries = m_remoteConnectViewModel.AccountDevices();
        m_window.UpdatePeerNavigation(entries.GetView(), m_deviceId,
            m_account && m_account->IsLoggedIn() && !m_account->IsLocked());
        const bool hostStreaming = (m_remoteSessions && m_remoteSessions->IsHostStreaming()) || ::Osmium::Core::IsServiceHostStreaming();
        m_window.UpdateLocalPresence(m_signaling && m_signaling->IsConnected(), hostStreaming, true);
        std::vector<hstring> visible;
        if (m_settingsModel.ShowSameAccountDevicesInSidebar && m_account && m_account->IsLoggedIn() && !m_quickLaunchSigningOut)
        {
            for (auto const& device : m_account->Devices())
            {
                const auto id = ::Osmium::Core::DeviceIdentity::NormalizeDeviceId(device.deviceId);
                if (id.empty() || id == std::wstring_view(m_deviceId) || !device.SupportsRemoteHost() ||
                    m_settingsModel.HiddenSidebarDeviceIds.contains(id)) continue;
                visible.emplace_back(device.deviceId);
            }
        }
        m_window.ApplySidebarVisibility(m_settingsModel.ShowLocalDeviceInSidebar, winrt::single_threaded_vector<hstring>(std::move(visible)).GetView());
    }

    void App::RefreshManagedDeviceSidebarPreferences()
    {
        if (!m_accountViewModel) return;
        for (const ::winrt::Osmium::ViewModels::RemoteDeviceEntry& device : m_accountViewModel.ManagedDevices())
        {
            const std::wstring id = ::Osmium::Core::DeviceIdentity::NormalizeDeviceId(std::wstring_view(device.DeviceId()));
            device.SetSidebarPreference(!m_settingsModel.HiddenSidebarDeviceIds.contains(id),
                m_settingsModel.ShowSameAccountDevicesInSidebar,
                device.SidebarToggleVisibility() == ::winrt::Microsoft::UI::Xaml::Visibility::Visible);
        }
    }

    void App::SetDeviceSidebarVisibility(::winrt::Osmium::ViewModels::RemoteDeviceEntry const& device, bool visible)
    {
        if (m_exiting || !device || !m_settingsModel.ShowSameAccountDevicesInSidebar ||
            device.SidebarToggleVisibility() != ::winrt::Microsoft::UI::Xaml::Visibility::Visible) return;
        bool current = false;
        for (const ::winrt::Osmium::ViewModels::RemoteDeviceEntry& entry : m_accountViewModel.ManagedDevices())
            if (entry == device) { current = true; break; }
        if (!current) return;
        const std::wstring id = ::Osmium::Core::DeviceIdentity::NormalizeDeviceId(std::wstring_view(device.DeviceId()));
        if (id.empty() || id == std::wstring_view(m_deviceId)) return;
        const bool previous = !m_settingsModel.HiddenSidebarDeviceIds.contains(id);
        if (previous == visible) return;
        try
        {
            const ::Osmium::Core::SettingsService service(::Osmium::Core::ExecutableDirectory());
            ::Osmium::Core::OsmiumSettings settings = service.ReadSettings();
            if (visible) settings.HiddenSidebarDeviceIds.erase(id);
            else settings.HiddenSidebarDeviceIds.insert(id);
            service.SaveSettings(settings);
            m_settingsModel.HiddenSidebarDeviceIds = std::move(settings.HiddenSidebarDeviceIds);
        }
        catch (::winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn("Could not save device sidebar preference: " + ::winrt::to_string(error.message()));
            ShowErrorDialog(::Osmium::Core::LocalizationService::GetString(L"Set_SidebarSaveFailed"));
            return;
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(error.what());
            ShowErrorDialog(::Osmium::Core::LocalizationService::GetString(L"Set_SidebarSaveFailed"));
            return;
        }
        RefreshManagedDeviceSidebarPreferences();
        RefreshSidebarNavigation();
    }

    void App::SaveSidebarPreference(hstring const& propertyName)
    {
        if (!m_identityInitialized || m_exiting) return;
        if (propertyName != L"ShowSameAccountDevicesInSidebar" && propertyName != L"ShowLocalDeviceInSidebar") return;
        const bool peers = propertyName == L"ShowSameAccountDevicesInSidebar";
        auto& saved = peers ? m_settingsModel.ShowSameAccountDevicesInSidebar : m_settingsModel.ShowLocalDeviceInSidebar;
        const bool value = peers ? m_settingsViewModel.ShowSameAccountDevicesInSidebar() : m_settingsViewModel.ShowLocalDeviceInSidebar();
        if (saved == value) return;
        try
        {
            const ::Osmium::Core::SettingsService service(::Osmium::Core::ExecutableDirectory());
            auto preferences = service.ReadSettings();
            if (peers) preferences.ShowSameAccountDevicesInSidebar = value;
            else preferences.ShowLocalDeviceInSidebar = value;
            service.SaveSettings(preferences);
            saved = value;
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not save sidebar preferences: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        if (saved != value)
        {
            if (peers) m_settingsViewModel.ShowSameAccountDevicesInSidebar(saved);
            else m_settingsViewModel.ShowLocalDeviceInSidebar(saved);
            ShowErrorDialog(::Osmium::Core::LocalizationService::GetString(L"Set_SidebarSaveFailed"));
            return;
        }
        RefreshManagedDeviceSidebarPreferences();
        RefreshSidebarNavigation();
    }

    std::optional<::Osmium::Core::AccountDevice> App::SelectedPeerDevice() const
    {
        if (!m_account || !m_account->IsLoggedIn() || m_quickLaunchSigningOut || !m_window) return std::nullopt;
        const auto id = m_window.SelectedPeerDeviceId();
        if (id.empty() || id == m_deviceId) return std::nullopt;
        return m_account->FindDevice(std::wstring_view(id));
    }

    void App::RefreshPeerDetails()
    {
        auto device = SelectedPeerDevice();
        if (!device) return;
        using ::Osmium::Core::LocalizationService;
        const auto hasText = [](std::wstring_view value) { return value.find_first_not_of(L" \t\r\n") != std::wstring_view::npos; };
        const std::wstring userId = m_account->UserId();
        const bool sameAccount = hasText(device->controllerUserId) && hasText(userId) &&
            std::ranges::equal(device->controllerUserId, userId, [](wchar_t left, wchar_t right)
            {
                return std::towlower(left) == std::towlower(right);
            });
        const std::wstring controllerId = ::Osmium::Core::DeviceIdentity::FormatDeviceId(device->controllerDeviceId);
        std::wstring controller = sameAccount ? device->controllerDeviceName : device->controllerUserName;
        if (sameAccount && !device->controllerDeviceId.empty())
        {
            const std::optional<::Osmium::Core::AccountDevice> registered = m_account->FindDevice(device->controllerDeviceId);
            if (registered && hasText(registered->deviceName)) controller = registered->deviceName;
        }
        if (!hasText(controller)) controller = device->controllerDeviceName;
        if (!hasText(controller) && sameAccount) controller = controllerId;
        if (!hasText(controller)) controller = LocalizationService::GetString(L"Acc_DefaultUser");
        const std::wstring whom = !sameAccount && hasText(device->hostDisplayName) ? device->hostDisplayName : device->deviceName;
        const std::array sessionArgs{controller, whom};
        const std::wstring sessionTitle = LocalizationService::Format(L"Session_WhoControllingWhomFmt", sessionArgs);
        const std::wstring overlayTitle = LocalizationService::Format(L"Session_ControllingOverlayFmt", sessionArgs);
        std::wstring lastActive = L"-";
        if (device->lastActiveAt > 0)
        {
            const std::chrono::sys_time<std::chrono::milliseconds> time{std::chrono::milliseconds{device->lastActiveAt}};
            try
            {
                lastActive = std::format(L"{:%Y-%m-%d %H:%M:%S}", std::chrono::floor<std::chrono::seconds>(std::chrono::current_zone()->to_local(time)));
            }
            catch (const std::exception& error)
            {
                if (m_logging) m_logging->Warn(std::string("Could not resolve local time: ") + error.what());
                lastActive = std::format(L"{:%Y-%m-%d %H:%M:%S} UTC", std::chrono::floor<std::chrono::seconds>(time));
            }
        }
        std::wstring wallpaperPath;
        try
        {
            EnsureWallpaperStore();
            wallpaperPath = m_wallpapers->GetWallpaperPath(device->deviceId).native();
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not locate the device wallpaper: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(std::string("Could not locate the device wallpaper: ") + error.what());
        }
        const ::winrt::Osmium::UI::Xaml::View::Pages::PeerDevicePage page = m_window.PeerDetails();
        page.SetDevice(::Osmium::Core::DeviceIdentity::FormatDeviceId(device->deviceId), device->deviceName, device->osVersion,
                       device->lastIp, lastActive, device->online, device->isBeingControlled, sessionTitle,
                       controllerId.empty() ? device->deviceName : controllerId, wallpaperPath, device->note);
        ::winrt::get_self<::winrt::Osmium::UI::Xaml::View::Pages::implementation::PeerDevicePage>(page)->SetControlOverlayTitle(::winrt::hstring{overlayTitle});
        RefreshPeerActions();
    }

}
