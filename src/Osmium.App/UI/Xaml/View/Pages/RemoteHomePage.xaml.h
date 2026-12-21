#pragma once

import std;
import winrt.Osmium.ViewModels;
import Osmium.UI.Shell.HeroCardShadowController;
import Osmium.UI.Shell.TrimmedToolTipController;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Microsoft.UI.Composition;
#include "UI/Xaml/View/Pages/RemoteHomePage.g.h"

namespace winrt::Osmium::UI::Xaml::View::Pages::implementation
{
    struct RemoteHomePage : RemoteHomePageT<RemoteHomePage>
    {
        void InitializeComponent();
        winrt::Osmium::ViewModels::RemoteHomeViewModel ViewModel() const { return m_viewModel; }
        hstring InputLocalizationKey(bool enabled) const;
        hstring AudioLocalizationKey(bool enabled) const;
        hstring RemoteAccessLocalizationKey(bool enabled) const;
        Microsoft::UI::Xaml::Visibility HostingVisibility(bool hosting) const noexcept;
        bool CanChangeHost(bool hosting) const noexcept { return !hosting; }
        void HostAction_Click(winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void ExtendedDisplayDisconnect_Click(winrt::Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void SystemServiceBar_CloseButtonClick(Microsoft::UI::Xaml::Controls::InfoBar const&, winrt::Windows::Foundation::IInspectable const&);
        void Page_Loaded(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void RefreshHeroWallpaper();
        void Page_Unloaded(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void HeroCard_SizeChanged(winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::SizeChangedEventArgs const&);

    private:
        void ViewModel_PropertyChanged(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args);
        void UpdateHeroCard();
        void UpdateHostOverlay();
        void RefreshExtendedDisplays();
        void ApplyHeroWallpaper(::winrt::Microsoft::UI::Xaml::Media::ImageSource const& source);
        winrt::fire_and_forget LoadHeroWallpaper(bool dark, bool offline, bool hosting, uint64_t revision);
        ::winrt::Microsoft::UI::Composition::CompositionRoundedRectangleGeometry m_heroClip{nullptr};
        ::Osmium::UI::Shell::HeroCardShadowController m_heroShadow;
        ::Osmium::UI::Shell::TrimmedToolTipController m_titleToolTip;
        ::Osmium::UI::Shell::TrimmedToolTipController m_profileToolTip;
        ::Osmium::UI::Shell::TrimmedToolTipController m_statusToolTip;
        winrt::Osmium::ViewModels::RemoteHomeViewModel m_viewModel;
        ::winrt::Microsoft::UI::Xaml::Data::INotifyPropertyChanged::PropertyChanged_revoker m_viewModelChanged;
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_hostOverlayFade{nullptr};
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Timeline::Completed_revoker m_hostOverlayFadeCompleted;
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_wallpaperFade{nullptr};
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Timeline::Completed_revoker m_wallpaperFadeCompleted;
        std::wstring m_wallpaperIdentity;
        bool m_wallpaperDark{}, m_wallpaperOffline{}, m_wallpaperHosting{};
        uint64_t m_wallpaperRevision{};
    };
}

namespace winrt::Osmium::UI::Xaml::View::Pages::factory_implementation
{
    struct RemoteHomePage : RemoteHomePageT<RemoteHomePage, implementation::RemoteHomePage> {};
}
