#pragma once

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Data;
#include "ViewModels/MessageCenterEntry.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct MessageCenterEntry : MessageCenterEntryT<MessageCenterEntry>
    {
        MessageCenterEntry(hstring const& id, hstring const& title, hstring const& preview, hstring const& publishedText,
                           hstring const& accessibleTitle, bool unread)
            : m_id(id), m_title(title), m_preview(preview), m_publishedText(publishedText),
              m_accessibleTitle(accessibleTitle), m_unread(unread) {}
        hstring Id() const { return m_id; }
        hstring Title() const { return m_title; }
        hstring Preview() const { return m_preview; }
        hstring PublishedText() const { return m_publishedText; }
        hstring AccessibleTitle() const { return m_accessibleTitle; }
        bool Unread() const noexcept { return m_unread; }
        void SetUnread(bool unread, hstring const& accessibleTitle);
        event_token PropertyChanged(::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler)
        { return m_propertyChanged.add(handler); }
        void PropertyChanged(event_token const& token) noexcept { m_propertyChanged.remove(token); }
        double UnreadOpacity() const noexcept { return m_unread ? 1.0 : 0.0; }
        Microsoft::UI::Xaml::Visibility PreviewVisibility() const noexcept
        {
            return std::wstring_view(m_preview).find_first_not_of(L" \t\r\n") == std::wstring_view::npos
                ? Microsoft::UI::Xaml::Visibility::Collapsed : Microsoft::UI::Xaml::Visibility::Visible;
        }

    private:
        hstring m_id, m_title, m_preview, m_publishedText, m_accessibleTitle;
        bool m_unread{};
        event<::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct MessageCenterEntry : MessageCenterEntryT<MessageCenterEntry, implementation::MessageCenterEntry> {};
}
