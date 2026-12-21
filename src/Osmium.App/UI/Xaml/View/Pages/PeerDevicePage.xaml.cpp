#include "XamlWorkaround.h"
#include <wil/resource.h>
#include "UI/Xaml/View/Pages/PeerDevicePage.xaml.h"
#include "Generated Files/UI/Xaml/View/Pages/PeerDevicePage.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Pages/PeerDevicePage.g.cpp")
#include "UI/Xaml/View/Pages/PeerDevicePage.g.cpp"
#endif

import winrt.Microsoft.UI.Xaml.Media;
import winrt_base;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import winrt.Windows.UI.ViewManagement;
import winrt.Microsoft.UI.Composition;
import winrt.Microsoft.UI.Xaml.Hosting;
import winrt.Windows.Foundation.Numerics;
import winrt.Windows.Storage.Streams;
import Osmium.Core.LocalizationService;
import winrt.Osmium.UI.Xaml.Control;
import Osmium.Core.WindowsWallpaper;
import Osmium.UI.Shell.PopupCornerHelper;

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;
    using winrt::Windows::Foundation::IInspectable;
    using ::Osmium::Core::LocalizationService;

    void PeerDevicePage::InitializeComponent()
    {
        PeerDevicePageT::InitializeComponent();
        ::Osmium::UI::Shell::AttachMenuFlyoutCornerBehavior(PeerHeaderFlyout(), PeerStatePill());
        ::Osmium::UI::Shell::AttachMenuFlyoutCornerBehavior(DockMoreFlyout(), HeroCardClipGrid());
        m_titleToolTip.Enable(PeerDeviceNameText());
        m_bannerToolTip.Enable(ActivePeerBannerTitle());
        m_transferToolTip.Enable(FileTransferButtonLabel());
        ActualThemeChanged([weak = get_weak()](auto const&, auto const&)
        {
            if (auto self = weak.get())
            {
                self->UpdatePill();
                self->HeroCardClipGrid_SizeChanged(nullptr, nullptr);
                self->RefreshWallpaper();
            }
        });
        SetActions(false, false, false, false, 0, L"");
        SetManagementActions(false, false, false, false, false, false, false);
    }

    void PeerDevicePage::Page_Loaded(IInspectable const&, RoutedEventArgs const&)
    {
        UpdateControlOverlay(false);
    }

    void PeerDevicePage::Page_Unloaded(IInspectable const&, RoutedEventArgs const&)
    {
        m_overlayFadeCompleted.revoke();
        if (m_overlayFade) m_overlayFade.Stop();
        m_overlayFade = nullptr;
        PeerControllingOverlay().Opacity(0);
        PeerControllingOverlay().Visibility(Visibility::Collapsed);
    }

    void PeerDevicePage::UpdateControlOverlay(bool animate)
    {
        using ::winrt::Microsoft::UI::Xaml::Media::Animation::DoubleAnimation;
        using ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard;
        using ::winrt::Microsoft::UI::Xaml::Media::Animation::Timeline;
        const Border overlay = PeerControllingOverlay();
        const double opacity = overlay.Visibility() == Visibility::Visible ? overlay.Opacity() : 0;
        m_overlayFadeCompleted.revoke();
        if (m_overlayFade) m_overlayFade.Stop();
        m_overlayFade = nullptr;

        const auto finish = [&]
        {
            overlay.Opacity(m_streaming ? 1 : 0);
            overlay.Visibility(m_streaming ? Visibility::Visible : Visibility::Collapsed);
        };
        if (!animate || !IsLoaded() || (m_streaming && opacity >= 1) || (!m_streaming && opacity <= 0))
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
            m_overlayFade = Resources().Lookup(box_value(hstring{m_streaming ? L"ControlOverlayFadeIn" : L"ControlOverlayFadeOut"})).as<Storyboard>();
            const Timeline animation = m_overlayFade.Children().GetAt(0);
            animation.as<DoubleAnimation>().From(box_value(opacity).as<::winrt::Windows::Foundation::IReference<double>>());
            Storyboard::SetTarget(animation, overlay);
            m_overlayFadeCompleted = m_overlayFade.as<Timeline>().Completed(::winrt::auto_revoke,
                [weak = get_weak(), streaming = m_streaming](IInspectable const& sender, IInspectable const&)
                {
                    const ::winrt::com_ptr<PeerDevicePage> page = weak.get();
                    if (!page || !page->m_overlayFade || page->m_overlayFade != sender.try_as<Storyboard>()) return;
                    page->m_overlayFadeCompleted.revoke();
                    page->PeerControllingOverlay().Opacity(streaming ? 1 : 0);
                    if (!streaming) page->PeerControllingOverlay().Visibility(Visibility::Collapsed);
                    page->m_overlayFade = nullptr;
                });
            m_overlayFade.Begin();
        }
        catch (::winrt::hresult_error const& error)
        {
            m_overlayFadeCompleted.revoke();
            m_overlayFade = nullptr;
            finish();
            OutputDebugStringW(error.message().c_str());
        }
    }

    void PeerDevicePage::UpdatePill()
    {
        const auto prefix = m_streaming ? L"OsmiumBadgeDanger" : m_online ? L"OsmiumBadgeSuccess" : L"OsmiumBadgeNeutral";
        auto resources = Application::Current().Resources();
        try
        {
            if (auto bg = resources.Lookup(box_value(hstring(std::wstring(prefix) + L"Bg"))).try_as<Media::Brush>()) PeerStatePill().Background(bg);
            if (auto fg = resources.Lookup(box_value(hstring(std::wstring(prefix) + L"Fg"))).try_as<Media::Brush>()) PeerStatePillText().Foreground(fg);
        }
        catch (winrt::hresult_error const&) {}
        PeerStatePillText().Text(LocalizationService::GetString(m_streaming ? L"Status_Streaming" : m_online ? L"Status_Online" : L"Status_Offline"));
        ::winrt::Osmium::UI::Xaml::Control::LiveLocalization::SetKey(PeerStatePillText(),
            m_streaming ? L"Xaml_Status_Streaming_Text" : m_online ? L"Xaml_Status_Online_Text" : L"Xaml_Status_Offline_Text");
    }

    void PeerDevicePage::SetDevice(hstring const& deviceId, hstring const& name, hstring const& os, hstring const& ip, hstring const& lastActive, bool online, bool streaming, hstring const& sessionTitle, hstring const& sessionDetail, hstring const& wallpaperPath, hstring const& note)
    {
        const bool changed = m_deviceId != deviceId;
        const bool streamingChanged = m_streaming != streaming;
        if (changed) SetStatus(L"");
        m_deviceId = deviceId;
        m_online = online;
        m_streaming = streaming;
        PeerDeviceNameText().Text(name);
        PeerDeviceNote().Text(note);
        PeerDeviceNote().Visibility(note.empty() ? Visibility::Collapsed : Visibility::Visible);
        PeerDeviceIdText().Text(deviceId);
        MetaOsValue().Text(os);
        MetaIpValue().Text(ip.empty() ? hstring(L"-") : ip);
        MetaActiveValue().Text(lastActive);
        UpdatePill();
        ActivePeerBannerTitle().Text(sessionTitle);
        ActivePeerBannerMessage().Text(sessionDetail);
        if (changed || !streaming) ActivePeerBanner().IsExpanded(false);
        ActivePeerBanner().Visibility(streaming ? Visibility::Visible : Visibility::Collapsed);
        if (streamingChanged) UpdateControlOverlay(true);
        m_wallpaperPath = wallpaperPath;
        RefreshWallpaper(changed);
    }

    void PeerDevicePage::RefreshWallpaper(bool reset)
    {
        if (m_deviceId.empty()) return;
        const bool dark = ActualTheme() == ElementTheme::Dark;
        const bool offline = !m_online;
        const bool blur = m_streaming;
        const std::wstring identity = ::Osmium::Core::WindowsWallpaper::WallpaperIdentity(
            std::filesystem::path(m_wallpaperPath.c_str()));
        if (!reset && identity == m_wallpaperIdentity && dark == m_wallpaperDark && offline == m_wallpaperOffline &&
            blur == m_wallpaperBlur && (m_wallpaperPending || HeroWallpaperImage().Source())) return;

        m_wallpaperIdentity = std::move(identity);
        m_wallpaperDark = dark;
        m_wallpaperOffline = offline;
        m_wallpaperBlur = blur;
        if (reset)
        {
            auto image = HeroWallpaperImage();
            Hosting::ElementCompositionPreview::GetElementVisual(image).StopAnimation(L"Opacity");
            image.Source(nullptr);
            image.Opacity(0);
            HeroWallpaperBackImage().Source(nullptr);
            HeroWallpaperBackImage().Opacity(0);
        }
        m_wallpaperPending = true;
        LoadWallpaper(m_wallpaperPath, dark, offline, blur, ++m_wallpaperRevision);
    }

    winrt::fire_and_forget PeerDevicePage::LoadWallpaper(hstring path, bool dark, bool offline, bool blur, uint64_t revision)
    {
        const ::winrt::com_ptr<PeerDevicePage> lifetime = get_strong();
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();
        using ::Osmium::Core::WindowsWallpaper;
        std::vector<std::uint8_t> png;
        try
        {
            ::winrt::init_apartment(::winrt::apartment_type::multi_threaded);
            const auto apartment = wil::scope_exit([] { ::winrt::uninit_apartment(); });
            if (!path.empty()) png = WindowsWallpaper::ReadHeroWallpaperPng(std::filesystem::path(path.c_str()), offline, blur);
            if (png.empty())
            {
                if (auto fallback = WindowsWallpaper::ResolveDefaultWindowsWallpaperPath(dark, true))
                    png = WindowsWallpaper::ReadHeroWallpaperPng(*fallback, offline, blur);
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
        if (revision != m_wallpaperRevision) co_return;
        try
        {
            if (!png.empty())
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
                if (revision != m_wallpaperRevision) co_return;

                auto front = HeroWallpaperImage();
                auto back = HeroWallpaperBackImage();
                const auto visual = Hosting::ElementCompositionPreview::GetElementVisual(front);
                visual.StopAnimation(L"Opacity");
                back.Source(front.Source());
                back.Opacity(back.Source() ? 1.0 : 0.0);
                front.Source(bitmap);
                front.Opacity(1.0);
                auto fade = visual.Compositor().CreateScalarKeyFrameAnimation();
                fade.InsertKeyFrame(0.0f, 0.0f);
                fade.InsertKeyFrame(1.0f, 1.0f);
                fade.Duration(std::chrono::milliseconds(back.Source() ? 420 : 380));
                visual.StartAnimation(L"Opacity", fade);
            }
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); }
        if (revision == m_wallpaperRevision) m_wallpaperPending = false;
    }

    void PeerDevicePage::SetControlOverlayTitle(hstring const& title)
    {
        PeerControllingTitleText().Text(title);
    }

    void PeerDevicePage::SetActions(bool computer, bool connect, bool disconnect, bool blacklist, int32_t cooldownSeconds, hstring const& duration)
    {
        const auto visible = computer ? Visibility::Visible : Visibility::Collapsed;
        const GridLength width{computer ? 1.0 : 0.0, computer ? GridUnitType::Star : GridUnitType::Pixel};
        ColDockConnect().Width(width);
        ColDockViewOnly().Width(width);
        FileTransferButton().Visibility(visible);
        DockConnectBtn().Visibility(visible);
        DockViewOnlyBtn().Visibility(visible);
        DockConnectDivider().Visibility(visible);
        MenuConnectItem().Visibility(visible);
        MenuViewOnlyItem().Visibility(visible);
        DockConnectBtn().IsEnabled(connect);
        DockViewOnlyBtn().IsEnabled(connect);
        MenuConnectItem().IsEnabled(connect);
        MenuViewOnlyItem().IsEnabled(connect);
        DockDisconnectBtn().IsEnabled(disconnect);
        BannerDisconnectBtn().IsEnabled(disconnect);
        DockBlacklistBtn().IsEnabled(blacklist);
        BannerBlacklistBtn().IsEnabled(blacklist);
        BannerBlacklistBtn().Visibility(blacklist ? Visibility::Visible : Visibility::Collapsed);
        DockBlacklistBtn().Visibility(computer ? Visibility::Visible : Visibility::Collapsed);
        DockBlacklistDivider().Visibility(DockBlacklistBtn().Visibility());
        ColDockBlacklist().Width(width);
        if (cooldownSeconds > 0)
        {
            const std::array args{std::to_wstring(cooldownSeconds)};
            DockConnectLabel().Text(LocalizationService::Format(L"Assist_ConnectCooldownFmt", args));
        }
        else DockConnectLabel().Text(LocalizationService::GetString(L"Peer_ConnectAction"));
        PeerControllingDurationText().Text(duration);
    }

    void PeerDevicePage::SetManagementActions(bool rename, bool showWake, bool showOnlinePower, bool canWake, bool canOnlinePower, bool profileComplete, bool hasMacs)
    {
        MenuRenameItem().IsEnabled(rename);
        FlyoutRenameDevice().IsEnabled(rename);
        const auto setPower = [](bool show, bool enabled, ColumnDefinition const& column, Button const& button, Border const& divider)
        {
            column.Width(GridLength{show ? 1.0 : 0.0, show ? GridUnitType::Star : GridUnitType::Pixel});
            button.Visibility(show ? Visibility::Visible : Visibility::Collapsed);
            divider.Visibility(button.Visibility());
            button.IsEnabled(enabled);
        };
        setPower(showWake, canWake, ColDockWake(), DockWakeBtn(), DockWakeDivider());
        setPower(showOnlinePower, canOnlinePower, ColDockRestart(), DockRestartBtn(), DockRestartDivider());
        setPower(showOnlinePower, canOnlinePower, ColDockShutdown(), DockShutdownBtn(), DockShutdownDivider());
        IInspectable profileTip{nullptr};
        if (!profileComplete) profileTip = box_value(hstring(LocalizationService::GetString(L"Power_ProfileIncompleteHint")));
        IInspectable wakeTip = profileTip;
        if (profileComplete && !hasMacs) wakeTip = box_value(hstring(LocalizationService::GetString(L"Power_TargetNoMacHint")));
        ToolTipService::SetToolTip(DockWakeBtn(), wakeTip);
        ToolTipService::SetToolTip(DockRestartBtn(), profileTip);
        ToolTipService::SetToolTip(DockShutdownBtn(), profileTip);
    }

    void PeerDevicePage::SetAnnotationAction(bool enabled)
    {
        MenuAnnotationItem().IsEnabled(enabled);
        FlyoutAnnotation().IsEnabled(enabled);
    }

    void PeerDevicePage::AnnotateDevice_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Annotate"); }
    void PeerDevicePage::RenamePeerDevice_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Rename"); }
    void PeerDevicePage::PowerWake_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Wake"); }
    void PeerDevicePage::PowerRestart_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Restart"); }
    void PeerDevicePage::PowerShutdown_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Shutdown"); }

    void PeerDevicePage::SetRemoteUpdateAction(bool visible, bool enabled)
    {
        MenuRemoteUpdateItem().Visibility(visible ? Visibility::Visible : Visibility::Collapsed);
        FlyoutRemoteUpdate().Visibility(MenuRemoteUpdateItem().Visibility());
        MenuRemoteUpdateItem().IsEnabled(enabled);
        FlyoutRemoteUpdate().IsEnabled(enabled);
    }

    void PeerDevicePage::RemoteUpdate_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"RemoteUpdate"); }

    void PeerDevicePage::SetStatus(hstring const& message) { ActionStatus().Text(message); }
    void PeerDevicePage::Request(hstring const& action) { m_actionRequested(*this, box_value(action)); }
    event_token PeerDevicePage::ActionRequested(winrt::Windows::Foundation::EventHandler<IInspectable> const& handler) { return m_actionRequested.add(handler); }
    void PeerDevicePage::ActionRequested(event_token const& token) noexcept { m_actionRequested.remove(token); }

    void PeerDevicePage::ConnectInteractive_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Connect"); }
    void PeerDevicePage::SetExtendedDisplayAction(bool visible, bool enabled, bool active, hstring const& description)
    {
        m_isExtendedDisplay = active;
        const auto visibility = visible ? Visibility::Visible : Visibility::Collapsed;
        ColDockExtDisplay().Width(visible ? GridLength{1, GridUnitType::Star} : GridLength{0, GridUnitType::Pixel});
        DockExtendedDisplayDivider().Visibility(visibility);
        DockExtendedDisplay().Visibility(visibility);
        DockExtendedDisplay().IsEnabled(enabled);
        DockExtendedDisplayLabel().Text(LocalizationService::GetString(active
            ? L"ExtDisplay_DisconnectAction" : L"ExtDisplay_UseAsAction"));
        ExtendedDisplayStatusCard().Visibility(active ? Visibility::Visible : Visibility::Collapsed);
        ExtendedDisplayStatus().Text(description);
    }

    void PeerDevicePage::ExtendedDisplay_Click(IInspectable const&, RoutedEventArgs const&)
    {
        Request(m_isExtendedDisplay ? L"DisconnectExtendedDisplay" : L"InviteExtendedDisplay");
    }

    void PeerDevicePage::ConnectViewOnly_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"ViewOnly"); }
    void PeerDevicePage::DisconnectPeerSession_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Disconnect"); }
    void PeerDevicePage::BlacklistController_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Blacklist"); }
    void PeerDevicePage::CopyDeviceId_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"CopyId"); }
    void PeerDevicePage::RefreshDevice_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"Refresh"); }
    void PeerDevicePage::FileTransfer_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"FileTransfer"); }
    void PeerDevicePage::ManageDevices_Click(IInspectable const&, RoutedEventArgs const&) { Request(L"ManageDevices"); }

    void PeerDevicePage::HeroCardClipGrid_SizeChanged(IInspectable const&, SizeChangedEventArgs const&)
    {
        try
        {
            auto grid = HeroCardClipGrid();
            if (!grid || grid.ActualWidth() <= 0 || grid.ActualHeight() <= 0) return;
            const auto visual = Hosting::ElementCompositionPreview::GetElementVisual(grid);
            if (!m_heroClip)
            {
                m_heroClip = visual.Compositor().CreateRoundedRectangleGeometry();
                m_heroClip.CornerRadius({12.0f, 12.0f});
                visual.Clip(visual.Compositor().CreateGeometricClip(m_heroClip));
            }
            m_heroClip.Size({static_cast<float>(grid.ActualWidth()), static_cast<float>(grid.ActualHeight())});
            m_shadow.Update(HeroCardShadowHost(), grid.ActualWidth(), grid.ActualHeight(), 12, ActualTheme() == ElementTheme::Dark);
        }
        catch (...) {}
    }

    void PeerDevicePage::WallpaperConnectBtn_PointerEntered(IInspectable const&, Input::PointerRoutedEventArgs const&)
    {
        WallpaperConnectPrompt().Opacity(WallpaperConnectBtn().IsEnabled() ? 1.0 : 0.0);
    }

    void PeerDevicePage::WallpaperConnectBtn_PointerExited(IInspectable const&, Input::PointerRoutedEventArgs const&)
    {
        WallpaperConnectPrompt().Opacity(0);
    }

    void PeerDevicePage::WallpaperConnectBtn_IsEnabledChanged(IInspectable const&, DependencyPropertyChangedEventArgs const&)
    {
        if (auto prompt = WallpaperConnectPrompt(); prompt && !WallpaperConnectBtn().IsEnabled()) prompt.Opacity(0);
    }
}
