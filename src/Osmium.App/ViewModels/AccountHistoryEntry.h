#pragma once

import winrt_base;
import winrt.Microsoft.UI.Xaml;
#include "ViewModels/AccountHistoryEntry.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct AccountHistoryEntry : AccountHistoryEntryT<AccountHistoryEntry>
    {
        AccountHistoryEntry(hstring const& title, hstring const& detail, hstring const& trailing, bool active)
            : m_title(title), m_detail(detail), m_trailing(trailing), m_active(active) {}
        hstring Title() const { return m_title; }
        hstring Detail() const { return m_detail; }
        hstring Trailing() const { return m_trailing; }
        Microsoft::UI::Xaml::Visibility ActiveVisibility() const noexcept
        {
            return m_active ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        Microsoft::UI::Xaml::Visibility InactiveVisibility() const noexcept
        {
            return m_active ? Microsoft::UI::Xaml::Visibility::Collapsed : Microsoft::UI::Xaml::Visibility::Visible;
        }

    private:
        hstring m_title, m_detail, m_trailing;
        bool m_active{};
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct AccountHistoryEntry : AccountHistoryEntryT<AccountHistoryEntry, implementation::AccountHistoryEntry> {};
}
