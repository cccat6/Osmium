#pragma once

import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Data;
#include "ViewModels/RemoteDeviceEntry.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct RemoteDeviceEntry : RemoteDeviceEntryT<RemoteDeviceEntry>
    {
        RemoteDeviceEntry(hstring const& deviceId, hstring const& displayText, hstring const& name, bool online)
            : m_deviceId(deviceId), m_displayText(displayText), m_name(name), m_online(online) {}
        RemoteDeviceEntry(hstring const& deviceId, hstring const& displayText, hstring const& name,
                          hstring const& detailText, bool online)
            : m_deviceId(deviceId), m_displayText(displayText), m_name(name), m_detailText(detailText), m_online(online) {}
        RemoteDeviceEntry(hstring const& deviceId, hstring const& displayText, hstring const& name,
                          hstring const& detailText, bool online, bool isBeingControlled, hstring const& tagColor)
            : m_deviceId(deviceId), m_displayText(displayText), m_name(name), m_detailText(detailText),
              m_tagColor(tagColor), m_online(online), m_isBeingControlled(isBeingControlled) {}
        hstring DeviceId() const { return m_deviceId; }
        hstring DisplayText() const { return m_displayText; }
        hstring Name() const { return m_name; }
        // This is the legacy account-device card's secondary line: presence, OS version, and last IP.
        hstring DetailText() const { return m_detailText; }
        void SetPresentation(hstring const& displayText, hstring const& detailText)
        {
            if (m_displayText != displayText)
            {
                m_displayText = displayText;
                m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"DisplayText"});
            }
            if (m_detailText != detailText)
            {
                m_detailText = detailText;
                m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"DetailText"});
            }
        }
        bool SidebarVisible() const noexcept { return m_sidebarVisible; }
        bool SidebarToggleEnabled() const noexcept { return m_sidebarEnabled; }
        ::winrt::Microsoft::UI::Xaml::Visibility SidebarToggleVisibility() const noexcept
        {
            using ::winrt::Microsoft::UI::Xaml::Visibility;
            return m_sidebarSupported ? Visibility::Visible : Visibility::Collapsed;
        }
        void SetSidebarPreference(bool visible, bool enabled, bool supported)
        {
            if (m_sidebarVisible == visible && m_sidebarEnabled == enabled && m_sidebarSupported == supported) return;
            m_sidebarVisible = visible;
            m_sidebarEnabled = enabled;
            m_sidebarSupported = supported;
            for (const wchar_t* name : {L"SidebarVisible", L"SidebarToggleEnabled", L"SidebarToggleVisibility"})
                m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
        }
        event_token PropertyChanged(::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler)
        {
            return m_propertyChanged.add(handler);
        }
        void PropertyChanged(event_token const& token) noexcept { m_propertyChanged.remove(token); }

        bool Online() const noexcept { return m_online; }
        bool IsBeingControlled() const noexcept { return m_isBeingControlled; }
        hstring TagColor() const { return m_tagColor; }
        Microsoft::UI::Xaml::Visibility PowerActionsVisibility() const noexcept
        {
            return !m_isCurrentDevice && m_isComputerDevice && m_allowRemotePower
                ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        Microsoft::UI::Xaml::Visibility WakeActionVisibility() const noexcept
        {
            return Online() ? Microsoft::UI::Xaml::Visibility::Collapsed : PowerActionsVisibility();
        }
        Microsoft::UI::Xaml::Visibility OnlinePowerActionsVisibility() const noexcept
        {
            return Online() ? PowerActionsVisibility() : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        bool CanManageActions() const noexcept { return !m_hostStreaming; }
        bool CanWake() const noexcept { return CanManageActions() && m_profileComplete && m_hasWakeMac; }
        bool CanPower() const noexcept { return CanManageActions() && m_profileComplete; }
        hstring WakeTooltip() const { return !m_profileComplete ? m_incompleteProfileTooltip : !m_hasWakeMac ? m_noMacTooltip : hstring{}; }
        hstring PowerTooltip() const { return m_profileComplete ? hstring{} : m_incompleteProfileTooltip; }
        void SetManagementTooltips(hstring const& noMacTooltip, hstring const& incompleteProfileTooltip)
        {
            if (m_noMacTooltip != noMacTooltip)
            {
                m_noMacTooltip = noMacTooltip;
                m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WakeTooltip"});
            }
            if (m_incompleteProfileTooltip != incompleteProfileTooltip)
            {
                m_incompleteProfileTooltip = incompleteProfileTooltip;
                m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WakeTooltip"});
                m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"PowerTooltip"});
            }
        }
        void SetManagementActions(bool isCurrentDevice, bool isComputerDevice, bool allowRemotePower, bool hasWakeMac,
                                  bool hostStreaming, bool profileComplete, hstring const& noMacTooltip,
                                  hstring const& incompleteProfileTooltip)
        {
            m_isCurrentDevice = isCurrentDevice;
            m_isComputerDevice = isComputerDevice;
            m_allowRemotePower = allowRemotePower;
            m_hasWakeMac = hasWakeMac;
            m_hostStreaming = hostStreaming;
            m_profileComplete = profileComplete;
            SetManagementTooltips(noMacTooltip, incompleteProfileTooltip);
        }
    private:
        hstring m_deviceId, m_displayText, m_name;
        hstring m_detailText;
        hstring m_tagColor;
        bool m_sidebarVisible{}, m_sidebarEnabled{}, m_sidebarSupported{};
        event<::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
        bool m_online{};
        bool m_isBeingControlled{};
        bool m_isCurrentDevice{}, m_isComputerDevice{}, m_allowRemotePower{}, m_hasWakeMac{}, m_hostStreaming{}, m_profileComplete{};
        hstring m_noMacTooltip, m_incompleteProfileTooltip;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct RemoteDeviceEntry : RemoteDeviceEntryT<RemoteDeviceEntry, implementation::RemoteDeviceEntry> {};
}
