#include "XamlWorkaround.h"
#include "UI/Xaml/Control/TogglePasswordBox.xaml.h"
#include "UI/Xaml/View/Pages/SettingsPage.xaml.h"
#include "Generated Files/UI/Xaml/View/Pages/SettingsPage.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Pages/SettingsPage.g.cpp")
#include "UI/Xaml/View/Pages/SettingsPage.g.cpp"
#endif

import std;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Windows.UI.ViewManagement;
import winrt.Microsoft.UI.Dispatching;
import Osmium.Core.QrCodeBitmap;
import Osmium.Core.LocalizationService;
import Osmium.UI.Xaml.Services.AccentResources;
import Osmium.UI.Shell.PopupCornerHelper;

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;

    SettingsPage::SettingsPage()
    {
        InitializeComponent();
        // The larger panels use runtime bindings to keep generated XAML code within MSVC's nesting limit.
        DataContext(m_viewModel);
        m_hostSettingsChanged = m_viewModel.as<::winrt::Microsoft::UI::Xaml::Data::INotifyPropertyChanged>().PropertyChanged(
            ::winrt::auto_revoke, {get_weak(), &SettingsPage::HostSettings_PropertyChanged});
        try
        {
            SponsorQrImage().Source(::Osmium::Core::CreateQrCodeBitmap(std::wstring_view(SponsorLink().NavigateUri().AbsoluteUri()), 224));
        }
        catch (::winrt::hresult_error const& error)
        {
            SponsorQrImage().Visibility(Visibility::Collapsed);
            OutputDebugStringW(error.message().c_str());
        }
        catch (std::exception const& error)
        {
            SponsorQrImage().Visibility(Visibility::Collapsed);
            OutputDebugStringA(error.what());
        }
        SettingsNavigation().SelectedItem(SettingsNavigation().MenuItems().GetAt(0));
        m_updateStatusToolTip.Enable(updateStatus_());
        m_logStatusToolTip.Enable(logStatus_());
        m_wakeResultToolTip.Enable(wakeResult_());
    }

    void SettingsPage::HostSettings_PropertyChanged(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
    {
        if (args.PropertyName() != L"HostSettingsEnabled" || m_viewModel.HostSettingsEnabled()) return;
        if (m_currentTabIndex == 1 || m_currentTabIndex == 2)
            SettingsNavigation().SelectedItem(SettingsNavigation().MenuItems().GetAt(0));
    }

    Visibility SettingsPage::BooleanVisibility(bool value) const noexcept
    {
        return value ? Visibility::Visible : Visibility::Collapsed;
    }

    Visibility SettingsPage::InverseBooleanVisibility(bool value) const noexcept
    {
        return value ? Visibility::Collapsed : Visibility::Visible;
    }

    void SettingsPage::RefreshDevicesIfSelected()
    {
        const ::winrt::Osmium::ViewModels::AccountViewModel account = m_viewModel.ManagedAccount();
        if (m_currentTabIndex == 6 && account && account.IsSignedIn()) account.RequestRefreshManagedDevices();
    }

    void SettingsPage::ResetVideoBitrate_Click(::winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        m_viewModel.ResetVideoBitrate();
    }

    void SettingsPage::CustomVideoFormat_Click(::winrt::Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
    {
        const Button button = sender.try_as<Button>();
        if (button && button.Tag()) ShowCustomVideoFormat(unbox_value<hstring>(button.Tag()) == L"Resolution");
    }

    ::winrt::fire_and_forget SettingsPage::ShowCustomVideoFormat(bool resolution)
    {
        [[maybe_unused]] const ::winrt::com_ptr<SettingsPage> lifetime = get_strong();
        if (!XamlRoot()) co_return;
        try
        {
            if (resolution)
            {
                m_viewModel.CustomVideoWidth(m_viewModel.VideoWidth() > 0 ? m_viewModel.VideoWidth() : 1920);
                m_viewModel.CustomVideoHeight(m_viewModel.VideoHeight() > 0 ? m_viewModel.VideoHeight() : 1080);
            }
            else m_viewModel.CustomVideoFrameRate(m_viewModel.VideoFrameRate() > 0 ? m_viewModel.VideoFrameRate() : 60);

            ContentDialog dialog;
            dialog.XamlRoot(XamlRoot());
            dialog.RequestedTheme(ActualTheme());
            dialog.DefaultButton(ContentDialogButton::Primary);
            dialog.Title(box_value(hstring(::Osmium::Core::LocalizationService::GetString(
                resolution ? L"Settings_CustomResLabel" : L"Settings_CustomFpsLabel"))));
            dialog.PrimaryButtonText(::Osmium::Core::LocalizationService::GetString(L"Dialog_Ok"));
            dialog.CloseButtonText(::Osmium::Core::LocalizationService::GetString(L"Dialog_Cancel"));
            dialog.Content(m_viewModel);
            dialog.ContentTemplate(Resources().Lookup(box_value(hstring{
                resolution ? L"CustomResolutionContent" : L"CustomFrameRateContent"})).as<DataTemplate>());
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || !IsLoaded()) co_return;

            if (resolution)
            {
                const double width = m_viewModel.CustomVideoWidth();
                const double height = m_viewModel.CustomVideoHeight();
                if (std::isfinite(width) && std::isfinite(height))
                    m_viewModel.SetVideoResolution(static_cast<int32_t>(std::clamp(width, 256.0, 8192.0)) & ~1,
                        static_cast<int32_t>(std::clamp(height, 144.0, 4320.0)) & ~1);
            }
            else
            {
                const double rate = m_viewModel.CustomVideoFrameRate();
                if (std::isfinite(rate)) m_viewModel.SetVideoFrameRate(static_cast<int32_t>(std::clamp(rate, 10.0, 460.0)));
            }
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
    }

    void SettingsPage::LocalDeviceAlias_LostFocus(::winrt::Windows::Foundation::IInspectable const&,
        RoutedEventArgs const&)
    {
        m_viewModel.RequestNamedAction(L"SaveLocalDeviceAlias");
    }

    void SettingsPage::BackgroundSource_Click(::winrt::Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
    {
        const MenuFlyoutItem item = sender.try_as<MenuFlyoutItem>();
        if (item && item.Tag()) m_viewModel.RequestNamedAction(unbox_value<hstring>(item.Tag()));
    }

    void SettingsPage::AccentSwatch_Click(::winrt::Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
    {
        const Button button = sender.try_as<Button>();
        const ::winrt::Microsoft::UI::Xaml::Media::SolidColorBrush brush =
            button ? button.Background().try_as<::winrt::Microsoft::UI::Xaml::Media::SolidColorBrush>() : nullptr;
        if (brush) WindowAccentPicker().Color(brush.Color());
    }

    void SettingsPage::WindowAccent_Opened(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Windows::Foundation::IInspectable const&)
    {
        m_openingAccent = m_viewModel.WindowAccentArgb();
        WindowAccentPicker().Color(::Osmium::UI::Xaml::Services::AccentColor(m_openingAccent));
    }

    void SettingsPage::WindowAccent_Closed(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Windows::Foundation::IInspectable const&)
    {
        const uint32_t color = ::Osmium::UI::Xaml::Services::AccentArgb(WindowAccentPicker().Color());
        if (color == m_openingAccent) return;
        m_viewModel.WindowAccentArgb(color);
        m_viewModel.RequestNamedAction(L"SaveAccent");
    }

    void SettingsPage::SettingsTabViewport_SizeChanged(::winrt::Windows::Foundation::IInspectable const&,
        SizeChangedEventArgs const& args)
    {
        const ::winrt::Windows::Foundation::Size size = args.NewSize();
        if (size.Width <= 0 || size.Height <= 0) return;
        ::winrt::Microsoft::UI::Xaml::Media::RectangleGeometry clip;
        clip.Rect({0, 0, size.Width, size.Height});
        SettingsTabViewport().Clip(clip);
    }

    void SettingsPage::SelectTab(hstring const& tab)
    {
        const hstring target = tab == L"AccessSecurity" ? hstring{L"CaptureSecurity"} : tab;
        for (const ::winrt::Windows::Foundation::IInspectable& entry : SettingsNavigation().MenuItems())
        {
            const NavigationViewItem item = entry.try_as<NavigationViewItem>();
            if (!item || unbox_value_or<hstring>(item.Tag(), L"") != target) continue;
            if (!item.IsEnabled() || ((target == L"CaptureSecurity" || target == L"RemotePower") &&
                !m_viewModel.HostSettingsEnabled())) return;
            if (SettingsNavigation().SelectedItem() == item)
            {
                if (target == L"Devices") RefreshDevicesIfSelected();
            }
            else SettingsNavigation().SelectedItem(item);

            if (tab == L"AccessSecurity")
            {
                DispatcherQueue().TryEnqueue(::winrt::Microsoft::UI::Dispatching::DispatcherQueuePriority::Low,
                    [weak = get_weak()]
                    {
                        if (const ::winrt::com_ptr<SettingsPage> page = weak.get(); page && page->IsLoaded() &&
                            page->m_currentTabIndex == 1 && page->m_viewModel.HostSettingsEnabled())
                        {
                            page->SettingsTabViewport().UpdateLayout();
                            ::winrt::Microsoft::UI::Xaml::BringIntoViewOptions options;
                            options.VerticalAlignmentRatio(0);
                            options.AnimationDesired(false);
                            page->AccessSecurityHeading().StartBringIntoView(options);
                        }
                    });
            }
            return;
        }
    }

    void SettingsPage::SettingsNavigation_SelectionChanged(NavigationView const&, NavigationViewSelectionChangedEventArgs const& args)
    {
        const NavigationViewItem item = args.SelectedItem().try_as<NavigationViewItem>();
        if (!item || !item.Tag()) return;
        const hstring tag = unbox_value<hstring>(item.Tag());
        const std::array panels{
            std::pair{L"General", GeneralPanel()}, std::pair{L"CaptureSecurity", CaptureSecurityPanel()},
            std::pair{L"RemotePower", RemotePowerPanel()}, std::pair{L"Video", VideoPanel()},
            std::pair{L"AudioInput", AudioInputPanel()}, std::pair{L"Network", NetworkPanel()},
            std::pair{L"Devices", DevicesPanel()}, std::pair{L"Advanced", AdvancedPanel()},
            std::pair{L"Sponsor", SponsorPanel()}, std::pair{L"About", AboutPanel()}};
        int targetIndex = -1;
        for (std::size_t i = 0; i < panels.size(); ++i)
            if (tag == panels[i].first) { targetIndex = static_cast<int>(i); break; }
        if (targetIndex < 0 || targetIndex == m_currentTabIndex) return;

        const int previous = m_currentTabIndex;
        m_currentTabIndex = targetIndex;
        if (tag == L"Devices") RefreshDevicesIfSelected();
        if (m_tabAnimation) m_tabAnimation.Stop();
        for (std::size_t i = 0; i < panels.size(); ++i)
            panels[i].second.Visibility(static_cast<int>(i) == targetIndex ? Visibility::Visible : Visibility::Collapsed);
        DispatcherQueue().TryEnqueue([weak = ::winrt::make_weak(panels[targetIndex].second)]
        {
            if (const auto panel = weak.get()) ::Osmium::UI::Shell::AttachPopupCornerTree(panel);
        });
        SettingsScroll().ChangeView(nullptr, box_value(0.0).as<::winrt::Windows::Foundation::IReference<double>>(), nullptr, true);
        if (previous < 0) return;

        try
        {
            if (!::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled()) return;
            using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;
            const double offset = std::clamp(SettingsTabViewport().ActualWidth() * 0.22, 64.0, 100.0) *
                (targetIndex > previous ? 1 : -1);
            m_tabAnimation = Resources().Lookup(box_value(L"SettingsTabEntrance")).as<Storyboard>();
            const Timeline slide = m_tabAnimation.Children().GetAt(0);
            const Timeline fade = m_tabAnimation.Children().GetAt(1);
            slide.as<DoubleAnimation>().From(box_value(offset).as<::winrt::Windows::Foundation::IReference<double>>());
            Storyboard::SetTarget(slide, SettingsTabViewport().RenderTransform());
            Storyboard::SetTarget(fade, SettingsTabViewport());
            m_tabAnimation.Begin();
        }
        catch (::winrt::hresult_error const& error)
        {
            OutputDebugStringW((L"Settings transition failed: " + std::wstring(error.message())).c_str());
        }
    }

    void SettingsPage::LanguagePreference_SelectionChanged(
        winrt::Windows::Foundation::IInspectable const& sender, SelectionChangedEventArgs const&)
    {
        const auto combo = sender.try_as<ComboBox>();
        if (!combo) return;
        m_viewModel.LanguageIndex(combo.SelectedIndex());
        // The app ignores the initial binding pass; subsequent user selections persist `auto` or an explicit locale.
        m_viewModel.RequestNamedAction(L"SaveLanguagePreference");
    }

    void SettingsPage::ThemePreference_SelectionChanged(
        winrt::Windows::Foundation::IInspectable const& sender, SelectionChangedEventArgs const&)
    {
        const auto combo = sender.try_as<ComboBox>();
        if (!combo) return;
        m_viewModel.ThemeIndex(combo.SelectedIndex());
        // Theme changes apply immediately so the page and every tracked window remain visually consistent.
        m_viewModel.RequestNamedAction(L"SaveThemePreference");
    }
}
