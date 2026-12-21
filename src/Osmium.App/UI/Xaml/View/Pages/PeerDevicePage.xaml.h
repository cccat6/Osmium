#pragma once

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Microsoft.UI.Composition;
import Osmium.UI.Shell.HeroCardShadowController;
import Osmium.UI.Shell.TrimmedToolTipController;
#include "UI/Xaml/View/Pages/PeerDevicePage.g.h"

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    struct PeerDevicePage : PeerDevicePageT<PeerDevicePage>
    {
        void InitializeComponent();
        void Page_Loaded(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Page_Unloaded(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void SetDevice(hstring const& deviceId, hstring const& name, hstring const& os, hstring const& ip, hstring const& lastActive, bool online, bool streaming, hstring const& sessionTitle, hstring const& sessionDetail, hstring const& wallpaperPath, hstring const& note);
        void SetControlOverlayTitle(hstring const& title);
        void SetActions(bool computer, bool connect, bool disconnect, bool blacklist, int32_t cooldownSeconds, hstring const& duration);
        void SetManagementActions(bool rename, bool showWake, bool showOnlinePower, bool canWake, bool canOnlinePower, bool profileComplete, bool hasMacs);
        void SetRemoteUpdateAction(bool visible, bool enabled);
        void SetAnnotationAction(bool enabled);
        void AnnotateDevice_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void SetExtendedDisplayAction(bool visible, bool enabled, bool active, hstring const& description);
        void SetStatus(hstring const& message);
        void RemoteUpdate_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ExtendedDisplay_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void RenamePeerDevice_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void PowerWake_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void PowerRestart_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void PowerShutdown_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        event_token ActionRequested(winrt::Windows::Foundation::EventHandler<winrt::Windows::Foundation::IInspectable> const& handler);
        void ActionRequested(event_token const& token) noexcept;
        void ConnectInteractive_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ConnectViewOnly_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void DisconnectPeerSession_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void BlacklistController_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void CopyDeviceId_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void RefreshDevice_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void FileTransfer_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ManageDevices_Click(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void HeroCardClipGrid_SizeChanged(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::SizeChangedEventArgs const&);
        void WallpaperConnectBtn_PointerEntered(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void WallpaperConnectBtn_PointerExited(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void WallpaperConnectBtn_IsEnabledChanged(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::DependencyPropertyChangedEventArgs const&);

    private:
        void UpdatePill();
        void UpdateControlOverlay(bool animate);
        void Request(hstring const& action);
        void RefreshWallpaper(bool reset = false);
        winrt::fire_and_forget LoadWallpaper(hstring path, bool dark, bool offline, bool blur, uint64_t revision);
        hstring m_deviceId, m_wallpaperPath;
        std::wstring m_wallpaperIdentity;
        uint64_t m_wallpaperRevision{};
        bool m_isExtendedDisplay{};
        bool m_online{}, m_streaming{}, m_wallpaperDark{}, m_wallpaperOffline{}, m_wallpaperBlur{}, m_wallpaperPending{};
        Microsoft::UI::Composition::CompositionRoundedRectangleGeometry m_heroClip{nullptr};
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_overlayFade{nullptr};
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Timeline::Completed_revoker m_overlayFadeCompleted;
        ::Osmium::UI::Shell::HeroCardShadowController m_shadow;
        ::Osmium::UI::Shell::TrimmedToolTipController m_titleToolTip;
        ::Osmium::UI::Shell::TrimmedToolTipController m_bannerToolTip;
        ::Osmium::UI::Shell::TrimmedToolTipController m_transferToolTip;
        winrt::event<winrt::Windows::Foundation::EventHandler<winrt::Windows::Foundation::IInspectable>> m_actionRequested;
    };
}

namespace winrt::Osmium::UI::Xaml::View::Pages::factory_implementation
{
    struct PeerDevicePage : PeerDevicePageT<PeerDevicePage, implementation::PeerDevicePage> {};
}
