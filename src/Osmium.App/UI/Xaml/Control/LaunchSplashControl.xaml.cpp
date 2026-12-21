#include "XamlWorkaround.h"
#include "UI/Xaml/Control/LaunchSplashControl.xaml.h"
#include "UI/Xaml/Control/LaunchSplashControl.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/LaunchSplashControl.g.cpp")
#include "UI/Xaml/Control/LaunchSplashControl.g.cpp"
#endif

import std;
import winrt.Windows.UI.ViewManagement;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml.Media.Imaging;

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    using namespace ::winrt::Microsoft::UI::Xaml;
    using namespace ::winrt::Microsoft::UI::Xaml::Media;
    using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;

    namespace
    {
        constexpr int FrameSize = 192;
        constexpr int Columns = 16;
        constexpr int FrameCount = 240;
        constexpr int FramesPerSecond = 120;
        constexpr std::chrono::seconds PlaybackDuration{FrameCount / FramesPerSecond};
    }

    LaunchSplashControl::LaunchSplashControl() { InitializeComponent(); }

    void LaunchSplashControl::Start()
    {
        Dismiss();
        try
        {
            if (!::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled()) return;
            AtlasImage().Source(::winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage{
                ::winrt::Windows::Foundation::Uri{L"ms-appx:///Assets/launch/osmium-launch-atlas.png"}});
            SplashRoot().Opacity(1);
            FrameOffset().X(0);
            FrameOffset().Y(0);
            m_frame = -1;
            Visibility(::winrt::Microsoft::UI::Xaml::Visibility::Visible);
            m_rendering = CompositionTarget::Rendering(::winrt::auto_revoke, {get_weak(), &LaunchSplashControl::OnRendering});
        }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            Dismiss();
        }
    }

    void LaunchSplashControl::OnRendering(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Windows::Foundation::IInspectable const&)
    {
        if (!IsLoaded()) return;
        try
        {
            // Startup can take time before the first frame is presented.
            if (!m_deadline)
            {
                m_started = std::chrono::steady_clock::now();
                m_deadline = DispatcherQueue().CreateTimer();
                m_deadline.Interval(PlaybackDuration);
                m_deadline.IsRepeating(false);
                m_deadlineTick = m_deadline.Tick(::winrt::auto_revoke, {get_weak(), &LaunchSplashControl::OnDeadline});
                m_deadline.Start();
            }
            AdvanceFrame();
        }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            Dismiss();
        }
    }

    void LaunchSplashControl::AdvanceFrame()
    {
        const auto elapsed = std::chrono::steady_clock::now() - m_started;
        if (elapsed < PlaybackDuration)
        {
            const int frame = static_cast<int>(std::chrono::duration<double>(elapsed).count() * FramesPerSecond);
            if (frame != m_frame)
            {
                m_frame = frame;
                FrameOffset().X(-static_cast<double>(frame % Columns) * FrameSize);
                FrameOffset().Y(-static_cast<double>(frame / Columns) * FrameSize);
            }
            return;
        }
        FadeOut();
    }

    void LaunchSplashControl::OnDeadline(::winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer const&,
        ::winrt::Windows::Foundation::IInspectable const&)
    {
        try { FadeOut(); }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            Dismiss();
        }
    }

    void LaunchSplashControl::StopPlayback() noexcept
    {
        m_rendering.revoke();
        m_deadlineTick.revoke();
        try { if (m_deadline) m_deadline.Stop(); }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        m_deadline = nullptr;
    }

    void LaunchSplashControl::FadeOut()
    {
        if (m_fade) return;
        StopPlayback();
        FrameOffset().X(-static_cast<double>((FrameCount - 1) % Columns) * FrameSize);
        FrameOffset().Y(-static_cast<double>((FrameCount - 1) / Columns) * FrameSize);
        m_fade = Resources().Lookup(box_value(L"LaunchSplashFade")).as<Storyboard>();
        const Timeline fade = m_fade.Children().GetAt(0);
        Storyboard::SetTarget(fade, SplashRoot());
        m_fadeCompleted = m_fade.as<Timeline>().Completed(::winrt::auto_revoke,
            [weak = get_weak()](::winrt::Windows::Foundation::IInspectable const&, ::winrt::Windows::Foundation::IInspectable const&)
            {
                if (const ::winrt::com_ptr<LaunchSplashControl> self = weak.get()) self->Dismiss();
            });
        m_fade.Begin();
    }

    void LaunchSplashControl::Dismiss() noexcept
    {
        StopPlayback();
        m_fadeCompleted.revoke();
        try
        {
            if (m_fade) m_fade.Stop();
            Visibility(::winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
            AtlasImage().Source(nullptr);
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        m_fade = nullptr;
    }

    void LaunchSplashControl::Control_Unloaded(::winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&) { Dismiss(); }
    void LaunchSplashControl::AtlasImage_Failed(::winrt::Windows::Foundation::IInspectable const&, ExceptionRoutedEventArgs const&) { Dismiss(); }
}
