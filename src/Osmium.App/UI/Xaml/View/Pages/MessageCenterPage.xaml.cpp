#include "XamlWorkaround.h"
#include "UI/Xaml/View/Pages/MessageCenterPage.xaml.h"
#include "Generated Files/UI/Xaml/View/Pages/MessageCenterPage.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Pages/MessageCenterPage.g.cpp")
#include "UI/Xaml/View/Pages/MessageCenterPage.g.cpp"
#endif

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    using namespace winrt::Windows::Foundation;

    MessageCenterPage::MessageCenterPage() { InitializeComponent(); }
    Visibility MessageCenterPage::MoreVisibility(bool value) const noexcept { return value ? Visibility::Visible : Visibility::Collapsed; }
    Visibility MessageCenterPage::StatusVisibility(::winrt::hstring const& value) const noexcept { return value.empty() ? Visibility::Collapsed : Visibility::Visible; }

    void MessageCenterPage::Message_Click(IInspectable const&, ItemClickEventArgs const& args)
    {
        const auto entry = args.ClickedItem().try_as<winrt::Osmium::ViewModels::MessageCenterEntry>();
        if (entry) m_viewModel.RequestOpen(entry.Id());
    }

    void MessageCenterPage::Delete_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        const auto item = sender.try_as<MenuFlyoutItem>();
        if (item && item.Tag()) m_viewModel.RequestDelete(unbox_value<hstring>(item.Tag()));
    }
}
