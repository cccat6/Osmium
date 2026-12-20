#pragma once

import winrt_base;
import winrt.Windows.Foundation.Collections;
import winrt.Microsoft.UI.Xaml.Data;
#include "ViewModels/MessageCenterViewModel.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct MessageCenterViewModel : MessageCenterViewModelT<MessageCenterViewModel>
    {
        using Entry = winrt::Osmium::ViewModels::MessageCenterEntry;
        MessageCenterViewModel() = default;
        Windows::Foundation::Collections::IObservableVector<Entry> Messages() const { return m_messages; }
        hstring Status() const { return m_status; }
        void Status(hstring const& value);
        bool HasMore() const noexcept { return m_hasMore; }
        void HasMore(bool value);
        bool IsLoading() const noexcept { return m_isLoading; }
        bool CanRefresh() const noexcept { return !m_isLoading; }
        void IsLoading(bool value);
        bool CanLoadMore() const noexcept { return m_hasMore && !m_isLoading; }
        bool CanMarkAllRead() const noexcept { return m_canMarkAllRead; }
        void CanMarkAllRead(bool value);
        bool HasNew() const noexcept { return m_hasNew; }
        void HasNew(bool value);
        Microsoft::UI::Xaml::Visibility NewBadgeVisibility() const noexcept
        {
            return m_hasNew ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        void RequestAction(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void RequestOpen(hstring const& id);
        void RequestDelete(hstring const& id);
        void RequestRefresh();
        event_token ActionRequested(Windows::Foundation::EventHandler<Windows::Foundation::IInspectable> const& handler);
        void ActionRequested(event_token const& token) noexcept;
        event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(event_token const& token) noexcept;
    private:
        void Notify(hstring const& name);
        Windows::Foundation::Collections::IObservableVector<Entry> m_messages{single_threaded_observable_vector<Entry>()};
        hstring m_status;
        bool m_hasMore{}, m_isLoading{}, m_canMarkAllRead{}, m_hasNew{};
        event<Windows::Foundation::EventHandler<Windows::Foundation::IInspectable>> m_actionRequested;
        event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct MessageCenterViewModel : MessageCenterViewModelT<MessageCenterViewModel, implementation::MessageCenterViewModel> {};
}
