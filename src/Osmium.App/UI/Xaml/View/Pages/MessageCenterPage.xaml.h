#pragma once

import winrt_base;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Osmium.ViewModels;
#include "UI/Xaml/View/Pages/MessageCenterPage.g.h"

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    struct MessageCenterPage : MessageCenterPageT<MessageCenterPage>
    {
        MessageCenterPage();
        winrt::Osmium::ViewModels::MessageCenterViewModel ViewModel() const { return m_viewModel; }
        Microsoft::UI::Xaml::Visibility MoreVisibility(bool value) const noexcept;
        Microsoft::UI::Xaml::Visibility StatusVisibility(::winrt::hstring const& value) const noexcept;
        void Message_Click(::winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Controls::ItemClickEventArgs const& args);
        void Delete_Click(::winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
    private:
        winrt::Osmium::ViewModels::MessageCenterViewModel m_viewModel;
    };
}

namespace winrt::Osmium::UI::Xaml::View::Pages::factory_implementation
{
    struct MessageCenterPage : MessageCenterPageT<MessageCenterPage, implementation::MessageCenterPage> {};
}
