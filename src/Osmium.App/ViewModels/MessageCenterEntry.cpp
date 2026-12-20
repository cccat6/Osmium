#include "XamlWorkaround.h"
#include "ViewModels/MessageCenterEntry.h"
#if __has_include("ViewModels/MessageCenterEntry.g.cpp")
#include "ViewModels/MessageCenterEntry.g.cpp"
#endif

namespace winrt::Osmium::ViewModels::implementation
{
    void MessageCenterEntry::SetUnread(bool unread, hstring const& accessibleTitle)
    {
        const bool unreadChanged = m_unread != unread;
        const bool titleChanged = m_accessibleTitle != accessibleTitle;
        m_unread = unread;
        m_accessibleTitle = accessibleTitle;
        if (unreadChanged)
        {
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"Unread"});
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UnreadOpacity"});
        }
        if (titleChanged)
            m_propertyChanged(*this, ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AccessibleTitle"});
    }
}
