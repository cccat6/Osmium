#include "XamlWorkaround.h"
#include <wil/resource.h>
#include "UI/Xaml/View/Pages/RemoteHomePage.xaml.h"
#include "Generated Files/UI/Xaml/View/Pages/RemoteHomePage.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Pages/RemoteHomePage.g.cpp")
#include "UI/Xaml/View/Pages/RemoteHomePage.g.cpp"
#endif

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import winrt.Windows.Storage.Streams;
import winrt.Windows.UI.ViewManagement;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Microsoft.UI.Xaml.Hosting;
import Osmium.Core.WindowsWallpaper;
import Osmium.UI.Shell.PopupCornerHelper;

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    using winrt::Windows::Foundation::IInspectable;
    using namespace Microsoft::UI::Xaml;

    void RemoteHomePage::InitializeComponent()
    {
        RemoteHomePageT::InitializeComponent();
        ::Osmium::UI::Shell::AttachMenuFlyoutCornerBehavior(
            DeviceHeaderButton().Flyout().try_as<::winrt::Microsoft::UI::Xaml::Controls::MenuFlyout>(), DeviceHeaderButton());
        ::Osmium::UI::Shell::AttachMenuFlyoutCornerBehavior(
            DockMoreButton().Flyout().try_as<::winrt::Microsoft::UI::Xaml::Controls::MenuFlyout>(), DockMoreButton());
        m_titleToolTip.Enable(deviceTitle_());
        m_profileToolTip.Enable(profile_());
        m_statusToolTip.Enable(status_());
        m_viewModelChanged = m_viewModel.as<::winrt::Microsoft::UI::Xaml::Data::INotifyPropertyChanged>().PropertyChanged(
            ::winrt::auto_revoke, {get_weak(), &RemoteHomePage::ViewModel_PropertyChanged});
        ActualThemeChanged([weak = get_weak()](auto const&, auto const&)
        {
            if (auto self = weak.get())
            {
                self->UpdateHeroCard();
                self->RefreshHeroWallpaper();
            }
        });
    }

    void RemoteHomePage::ViewModel_PropertyChanged(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
    {
        const hstring name = args.PropertyName();
        if (name == L"IsConnected" || name == L"IsHosting") RefreshHeroWallpaper();
        if (name == L"IsHosting") UpdateHostOverlay();
        else if (std::wstring_view(name).starts_with(L"ExtendedDisplay")) RefreshExtendedDisplays();
    }

    hstring RemoteHomePage::InputLocalizationKey(bool enabled) const
    {
        return enabled ? L"Xaml_Dock_InteractiveOn_Text" : L"Xaml_Dock_ViewOnlyOn_Text";
    }

    hstring RemoteHomePage::AudioLocalizationKey(bool enabled) const
    {
        return enabled ? L"Xaml_Dock_AudioOn_Text" : L"Xaml_Dock_AudioMuted_Text";
    }

    hstring RemoteHomePage::RemoteAccessLocalizationKey(bool enabled) const
    {
        return enabled ? L"Xaml_Home_DisableRemote_Text" : L"Xaml_Home_EnableRemote_Text";
    }

    Visibility RemoteHomePage::HostingVisibility(bool hosting) const noexcept
    {
        return hosting ? Visibility::Visible : Visibility::Collapsed;
    }

    void RemoteHomePage::HostAction_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        m_viewModel.RequestHostAction(unbox_value<hstring>(sender.as<FrameworkElement>().Tag()));
    }

    void RemoteHomePage::SystemServiceBar_CloseButtonClick(Microsoft::UI::Xaml::Controls::InfoBar const&, IInspectable const&)
    {
        m_viewModel.DismissServicePrompt();
    }

    void RemoteHomePage::Page_Loaded(IInspectable const&, RoutedEventArgs const&)
    {
        UpdateHeroCard();
        UpdateHostOverlay();
        RefreshHeroWallpaper();
        RefreshExtendedDisplays();
    }

    void RemoteHomePage::Page_Unloaded(IInspectable const&, RoutedEventArgs const&)
    {
        m_hostOverlayFadeCompleted.revoke();
        if (m_hostOverlayFade) m_hostOverlayFade.Stop();
        m_hostOverlayFade = nullptr;
        HostControllingOverlay().Opacity(0);
        HostControllingOverlay().Visibility(Visibility::Collapsed);
        ++m_wallpaperRevision;
        m_wallpaperFadeCompleted.revoke();
        if (m_wallpaperFade) m_wallpaperFade.Stop();
        m_wallpaperFade = nullptr;
    }

    void RemoteHomePage::HeroCard_SizeChanged(IInspectable const&, SizeChangedEventArgs const&)
    {
        UpdateHeroCard();
    }

    void RemoteHomePage::RefreshExtendedDisplays()
    {
        ExtendedDisplaysCard().Visibility(HostingVisibility(m_viewModel.ExtendedDisplaySupported()));
        const auto displays = m_viewModel.ExtendedDisplays();
        AddExtendedDisplay().IsEnabled(!m_viewModel.ExtendedDisplayBusy());
        InstallExtendedDisplayDriver().IsEnabled(!m_viewModel.ExtendedDisplayBusy());
        InstallExtendedDisplayDriver().Visibility(HostingVisibility(m_viewModel.ExtendedDisplayNeedsDriver()));
        ArrangeExtendedDisplays().Visibility(HostingVisibility(displays && displays.Size() > 0));
    }

    void RemoteHomePage::ExtendedDisplayDisconnect_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        const auto sessionId = unbox_value<hstring>(sender.as<FrameworkElement>().Tag());
        m_viewModel.RequestHostAction(hstring{ L"DisconnectExtendedDisplay:" } + sessionId);
    }

    void RemoteHomePage::UpdateHostOverlay()
    {
        using ::winrt::Microsoft::UI::Xaml::Media::Animation::DoubleAnimation;
        using ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard;
        using ::winrt::Microsoft::UI::Xaml::Media::Animation::Timeline;
        if (!IsLoaded()) return;
        const bool hosting = m_viewModel.IsHosting();
        const ::winrt::Microsoft::UI::Xaml::Controls::Border overlay = HostControllingOverlay();
        const double opacity = overlay.Visibility() == Visibility::Visible ? overlay.Opacity() : 0;
        m_hostOverlayFadeCompleted.revoke();
        if (m_hostOverlayFade) m_hostOverlayFade.Stop();
        m_hostOverlayFade = nullptr;

        const auto finish = [&]
        {
            overlay.Opacity(hosting ? 1 : 0);
            overlay.Visibility(hosting ? Visibility::Visible : Visibility::Collapsed);
        };
        if ((hosting && opacity >= 1) || (!hosting && opacity <= 0))
        {
            finish();
            return;
        }
        try
        {
            if (!::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled())
            {
                finish();
                return;
            }
            overlay.Visibility(Visibility::Visible);
            overlay.Opacity(opacity);
            m_hostOverlayFade = Resources().Lookup(box_value(hstring{hosting ? L"HostOverlayFadeIn" : L"HostOverlayFadeOut"})).as<Storyboard>();
            const Timeline animation = m_hostOverlayFade.Children().GetAt(0);
            animation.as<DoubleAnimation>().From(box_value(opacity).as<::winrt::Windows::Foundation::IReference<double>>());
            Storyboard::SetTarget(animation, overlay);
            m_hostOverlayFadeCompleted = m_hostOverlayFade.as<Timeline>().Completed(::winrt::auto_revoke,
                [weak = get_weak(), hosting](IInspectable const& sender, IInspectable const&)
                {
                    const ::winrt::com_ptr<RemoteHomePage> page = weak.get();
                    if (!page || !page->m_hostOverlayFade || page->m_hostOverlayFade != sender.try_as<Storyboard>()) return;
                    page->m_hostOverlayFadeCompleted.revoke();
                    page->HostControllingOverlay().Opacity(hosting ? 1 : 0);
                    if (!hosting) page->HostControllingOverlay().Visibility(Visibility::Collapsed);
                    page->m_hostOverlayFade = nullptr;
                });
            m_hostOverlayFade.Begin();
        }
        catch (const ::winrt::hresult_error& error)
        {
            m_hostOverlayFadeCompleted.revoke();
            m_hostOverlayFade = nullptr;
            finish();
            OutputDebugStringW(error.message().c_str());
        }
    }

    void RemoteHomePage::UpdateHeroCard()
    {
        const ::winrt::Microsoft::UI::Xaml::Controls::Grid card = HeroCard();
        if (!card || card.ActualWidth() <= 0 || card.ActualHeight() <= 0) return;
        try
        {
            const ::winrt::Microsoft::UI::Composition::Visual visual =
                ::winrt::Microsoft::UI::Xaml::Hosting::ElementCompositionPreview::GetElementVisual(card);
            if (!m_heroClip)
            {
                m_heroClip = visual.Compositor().CreateRoundedRectangleGeometry();
                m_heroClip.CornerRadius({12.0f, 12.0f});
                visual.Clip(visual.Compositor().CreateGeometricClip(m_heroClip));
            }
            m_heroClip.Size({static_cast<float>(card.ActualWidth()), static_cast<float>(card.ActualHeight())});
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        m_heroShadow.Update(HeroShadowHost(), card.ActualWidth(), card.ActualHeight(), 12, ActualTheme() == ElementTheme::Dark);
    }

    void RemoteHomePage::RefreshHeroWallpaper()
    {
        if (!IsLoaded()) return;
        LoadHeroWallpaper(ActualTheme() == ElementTheme::Dark, !m_viewModel.IsConnected(), m_viewModel.IsHosting(), ++m_wallpaperRevision);
    }

    void RemoteHomePage::ApplyHeroWallpaper(
        ::winrt::Microsoft::UI::Xaml::Media::ImageSource const& source)
    {
        using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;
        const bool first = !HeroWallpaper().Source();
        const bool keepFront = !m_wallpaperFade || HeroWallpaper().Opacity() >= 0.45;
        m_wallpaperFadeCompleted.revoke();
        if (m_wallpaperFade) m_wallpaperFade.Stop();
        m_wallpaperFade = nullptr;
        if (!source)
        {
            HeroWallpaper().Source(nullptr);
            HeroWallpaper().Opacity(0);
            HeroWallpaperBack().Source(nullptr);
            HeroWallpaperBack().Opacity(0);
            return;
        }
        if (first)
        {
            HeroWallpaperBack().Source(nullptr);
            HeroWallpaperBack().Opacity(0);
        }
        else
        {
            if (keepFront) HeroWallpaperBack().Source(HeroWallpaper().Source());
            HeroWallpaperBack().Opacity(1);
        }
        HeroWallpaper().Source(source);
        HeroWallpaper().Opacity(1);
        try
        {
            if (!::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled())
            {
                HeroWallpaperBack().Source(nullptr);
                HeroWallpaperBack().Opacity(0);
                return;
            }
            m_wallpaperFade = Resources().Lookup(box_value(hstring{first ? L"HeroWallpaperFirstFade" : L"HeroWallpaperCrossFade"})).as<Storyboard>();
            const Timeline animation = m_wallpaperFade.Children().GetAt(0);
            Storyboard::SetTarget(animation, HeroWallpaper());
            m_wallpaperFadeCompleted = m_wallpaperFade.as<Timeline>().Completed(::winrt::auto_revoke,
                [weak = get_weak()](::winrt::Windows::Foundation::IInspectable const& sender,
                    ::winrt::Windows::Foundation::IInspectable const&)
                {
                    const ::winrt::com_ptr<RemoteHomePage> page = weak.get();
                    if (!page || !page->m_wallpaperFade || page->m_wallpaperFade != sender.try_as<Storyboard>()) return;
                    page->m_wallpaperFadeCompleted.revoke();
                    page->HeroWallpaperBack().Source(nullptr);
                    page->HeroWallpaperBack().Opacity(0);
                    page->m_wallpaperFade = nullptr;
                });
            m_wallpaperFade.Begin();
        }
        catch (const ::winrt::hresult_error& error)
        {
            m_wallpaperFadeCompleted.revoke();
            m_wallpaperFade = nullptr;
            HeroWallpaperBack().Source(nullptr);
            HeroWallpaperBack().Opacity(0);
            OutputDebugStringW(error.message().c_str());
        }
    }

    winrt::fire_and_forget RemoteHomePage::LoadHeroWallpaper(bool dark, bool offline, bool hosting, uint64_t revision)
    {
        const ::winrt::com_ptr<RemoteHomePage> lifetime = get_strong();
        const bool canReuse = HeroWallpaper().Source() && dark == m_wallpaperDark &&
            offline == m_wallpaperOffline && hosting == m_wallpaperHosting;
        const std::wstring previousIdentity = m_wallpaperIdentity;
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();
        using ::Osmium::Core::WindowsWallpaper;
        std::vector<std::uint8_t> png;
        std::wstring identity;
        bool unchanged = false;
        try
        {
            ::winrt::init_apartment(::winrt::apartment_type::multi_threaded);
            const auto apartment = wil::scope_exit([] { ::winrt::uninit_apartment(); });
            const std::optional<std::filesystem::path> path = WindowsWallpaper::ResolveCurrentDesktopWallpaperPath();
            if (path) identity = WindowsWallpaper::WallpaperIdentity(*path);
            unchanged = canReuse && identity == previousIdentity;
            if (!unchanged)
            {
                if (path) png = WindowsWallpaper::ReadHeroWallpaperPng(*path, offline, hosting);
                if (png.empty())
                    if (const std::optional<std::filesystem::path> fallback = WindowsWallpaper::ResolveDefaultWindowsWallpaperPath(dark, false))
                        png = WindowsWallpaper::ReadHeroWallpaperPng(*fallback, offline, hosting);
            }
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); }

        try { co_await uiThread; }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            co_return;
        }
        if (revision != m_wallpaperRevision || unchanged || png.empty()) co_return;
        try
        {
            winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
            winrt::Windows::Storage::Streams::DataWriter writer(stream.GetOutputStreamAt(0));
            writer.WriteBytes(png);
            co_await writer.StoreAsync();
            writer.DetachStream();
            co_await stream.FlushAsync();
            stream.Seek(0);
            Media::Imaging::BitmapImage bitmap;
            co_await bitmap.SetSourceAsync(stream);
            if (revision == m_wallpaperRevision)
            {
                m_wallpaperIdentity = std::move(identity);
                m_wallpaperDark = dark;
                m_wallpaperOffline = offline;
                m_wallpaperHosting = hosting;
                ApplyHeroWallpaper(bitmap);
            }
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); }
    }
}
