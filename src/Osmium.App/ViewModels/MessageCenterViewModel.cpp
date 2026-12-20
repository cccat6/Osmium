#include "XamlWorkaround.h"
#include "ViewModels/MessageCenterViewModel.h"
import winrt.Microsoft.UI.Xaml.Controls;
#if __has_include("ViewModels/MessageCenterViewModel.g.cpp")
#include "ViewModels/MessageCenterViewModel.g.cpp"
#endif

namespace winrt::Osmium::ViewModels::implementation
{
    using namespace Windows::Foundation;
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Data;

    void MessageCenterViewModel::Notify(hstring const& name)
    {
        m_propertyChanged(*this, PropertyChangedEventArgs{name});
    }

    void MessageCenterViewModel::Status(hstring const& value)
    {
        if (m_status == value) return;
        m_status = value;
        Notify(L"Status");
    }

    void MessageCenterViewModel::HasMore(bool value)
    {
        if (m_hasMore == value) return;
        m_hasMore = value;
        Notify(L"HasMore");
        Notify(L"CanLoadMore");
    }

    void MessageCenterViewModel::IsLoading(bool value)
    {
        if (m_isLoading == value) return;
        m_isLoading = value;
        Notify(L"IsLoading");
        Notify(L"CanRefresh");
        Notify(L"CanLoadMore");
    }

    void MessageCenterViewModel::CanMarkAllRead(bool value)
    {
        if (m_canMarkAllRead == value) return;
        m_canMarkAllRead = value;
        Notify(L"CanMarkAllRead");
    }

    void MessageCenterViewModel::HasNew(bool value)
    {
        if (m_hasNew == value) return;
        m_hasNew = value;
        Notify(L"HasNew");
        Notify(L"NewBadgeVisibility");
    }

    void MessageCenterViewModel::RequestAction(IInspectable const& sender, RoutedEventArgs const&)
    {
        const auto button = sender.try_as<Microsoft::UI::Xaml::Controls::Button>();
        if (button && button.Tag()) m_actionRequested(*this, button.Tag());
    }

    void MessageCenterViewModel::RequestOpen(hstring const& id) { m_actionRequested(*this, box_value(hstring{L"Open:" + std::wstring(id)})); }
    void MessageCenterViewModel::RequestDelete(hstring const& id) { m_actionRequested(*this, box_value(hstring{L"Delete:" + std::wstring(id)})); }
    void MessageCenterViewModel::RequestRefresh() { m_actionRequested(*this, box_value(L"Refresh")); }
    event_token MessageCenterViewModel::ActionRequested(EventHandler<IInspectable> const& handler) { return m_actionRequested.add(handler); }
    void MessageCenterViewModel::ActionRequested(event_token const& token) noexcept { m_actionRequested.remove(token); }
    event_token MessageCenterViewModel::PropertyChanged(PropertyChangedEventHandler const& handler) { return m_propertyChanged.add(handler); }
    void MessageCenterViewModel::PropertyChanged(event_token const& token) noexcept { m_propertyChanged.remove(token); }
}
