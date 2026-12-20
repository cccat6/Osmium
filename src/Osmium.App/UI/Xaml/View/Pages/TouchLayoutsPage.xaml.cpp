#include "XamlWorkaround.h"
#include "UI/Xaml/View/Pages/TouchLayoutsPage.xaml.h"
#include "Generated Files/UI/Xaml/View/Pages/TouchLayoutsPage.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Pages/TouchLayoutsPage.g.cpp")
#include "UI/Xaml/View/Pages/TouchLayoutsPage.g.cpp"
#endif

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    TouchLayoutsPage::TouchLayoutsPage()
    {
        InitializeComponent();
    }

    Microsoft::UI::Xaml::Visibility TouchLayoutsPage::OwnedLayoutActionsVisibility(int32_t mode) const noexcept
    {
        using Microsoft::UI::Xaml::Visibility;
        return mode == 0 ? Visibility::Visible : Visibility::Collapsed;
    }

    Microsoft::UI::Xaml::Visibility TouchLayoutsPage::SharedLayoutActionsVisibility(int32_t mode) const noexcept
    {
        using Microsoft::UI::Xaml::Visibility;
        return mode == 0 ? Visibility::Collapsed : Visibility::Visible;
    }
}
