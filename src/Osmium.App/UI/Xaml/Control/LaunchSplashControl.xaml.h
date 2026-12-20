#pragma once

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Animation;
#include "UI/Xaml/Control/LaunchSplashControl.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct LaunchSplashControl : LaunchSplashControlT<LaunchSplashControl>
    {
        LaunchSplashControl();
        void Start();
        void Dismiss() noexcept;
        void Control_Unloaded(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void AtlasImage_Failed(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::ExceptionRoutedEventArgs const&);

    private:
        void OnRendering(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Windows::Foundation::IInspectable const&);
        void AdvanceFrame();
        void FadeOut();
        void StopPlayback() noexcept;
        void OnDeadline(::winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer const& sender,
            ::winrt::Windows::Foundation::IInspectable const& args);
        ::winrt::Microsoft::UI::Xaml::Media::CompositionTarget::Rendering_revoker m_rendering;
        ::winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_deadline{nullptr};
        ::winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer::Tick_revoker m_deadlineTick;
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_fade{nullptr};
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Timeline::Completed_revoker m_fadeCompleted;
        std::chrono::steady_clock::time_point m_started{};
        int m_frame{-1};
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct LaunchSplashControl : LaunchSplashControlT<LaunchSplashControl, implementation::LaunchSplashControl> {};
}
