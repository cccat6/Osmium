#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/MainWindow.xaml.h"

import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Windows.UI.ViewManagement;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    using namespace ::winrt::Microsoft::UI::Xaml;
    using namespace ::winrt::Microsoft::UI::Xaml::Controls;
    using namespace ::winrt::Microsoft::UI::Xaml::Media;
    using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;

    void MainWindow::SidebarContentViewport_SizeChanged(::winrt::Windows::Foundation::IInspectable const&,
        SizeChangedEventArgs const& args)
    {
        const ::winrt::Windows::Foundation::Size size = args.NewSize();
        if (size.Width <= 0 || size.Height <= 0) return;
        RectangleGeometry clip;
        clip.Rect({0, 0, size.Width, size.Height});
        SidebarContentViewport().Clip(clip);
    }

    int MainWindow::SidebarItemIndex(hstring const& tag)
    {
        int index = 0;
        using NavigationItems = ::winrt::Windows::Foundation::Collections::IVector<::winrt::Windows::Foundation::IInspectable>;
        for (const NavigationItems& items : {NavigationRoot().MenuItems(), NavigationRoot().FooterMenuItems()})
        {
            for (const ::winrt::Windows::Foundation::IInspectable& entry : items)
            {
                const NavigationViewItem item = entry.try_as<NavigationViewItem>();
                if (item && unbox_value_or<hstring>(item.Tag(), L"") == tag) return index;
                ++index;
            }
        }
        return -1;
    }

    void MainWindow::AnimateSidebarSelection(hstring const& previous, hstring const& current)
    {
        const int previousIndex = SidebarItemIndex(previous);
        const int currentIndex = SidebarItemIndex(current);
        try
        {
            if (m_sidebarAnimation) m_sidebarAnimation.Stop();
            if (previousIndex < 0 || currentIndex < 0 || previousIndex == currentIndex ||
                !SidebarContentViewport().IsLoaded() || !::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled()) return;

            const double distance = std::clamp(SidebarContentViewport().ActualHeight() * 0.22, 64.0, 100.0);
            const double offset = currentIndex > previousIndex ? distance : -distance;
            m_sidebarAnimation = SidebarContentViewport().Resources().Lookup(box_value(L"SidebarContentEntrance")).as<Storyboard>();
            const Timeline slide = m_sidebarAnimation.Children().GetAt(0);
            const Timeline fade = m_sidebarAnimation.Children().GetAt(1);
            slide.as<DoubleAnimation>().From(box_value(offset).as<::winrt::Windows::Foundation::IReference<double>>());
            Storyboard::SetTarget(slide, SidebarContent().RenderTransform().as<TranslateTransform>());
            Storyboard::SetTarget(fade, SidebarContent());
            m_sidebarAnimation.Begin();
        }
        catch (::winrt::hresult_error const& error)
        {
            OutputDebugStringW((L"Sidebar transition failed: " + std::wstring(error.message())).c_str());
        }
    }
}
