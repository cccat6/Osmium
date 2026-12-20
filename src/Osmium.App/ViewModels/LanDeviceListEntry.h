#pragma once

import winrt_base;
import winrt.Microsoft.UI.Xaml;
#include "ViewModels/LanDeviceListEntry.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct LanDeviceListEntry : LanDeviceListEntryT<LanDeviceListEntry>
    {
        LanDeviceListEntry(hstring const& name, hstring const& details, bool online, bool paired)
            : m_name(name), m_details(details), m_online(online), m_paired(paired) {}

        hstring Name() const { return m_name; }
        hstring Details() const { return m_details; }
        double Opacity() const noexcept { return m_online ? 1.0 : 0.65; }
        ::winrt::Microsoft::UI::Xaml::Visibility DefaultNameVisibility() const noexcept
        {
            return m_online && !m_paired ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility OnlineNameVisibility() const noexcept
        {
            return m_online && m_paired ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility OfflineNameVisibility() const noexcept
        {
            return m_online ? ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed : ::winrt::Microsoft::UI::Xaml::Visibility::Visible;
        }

    private:
        hstring m_name, m_details;
        bool m_online, m_paired;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct LanDeviceListEntry : LanDeviceListEntryT<LanDeviceListEntry, implementation::LanDeviceListEntry> {};
}
