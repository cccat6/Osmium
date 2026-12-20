#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/MainWindow.xaml.h"

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.UI.ViewManagement;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Animation;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    using namespace ::winrt::Microsoft::UI::Xaml;
    using namespace ::winrt::Microsoft::UI::Xaml::Media;
    using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;

    double MainWindow::BackgroundOpacity()
    {
        const bool dark = Root().ActualTheme() == ElementTheme::Dark;
        return dark ? 0.44 - 0.16 * m_backgroundBrightness : 0.31 + 0.16 * m_backgroundBrightness;
    }

    void MainWindow::StopBackgroundTransition() noexcept
    {
        m_backgroundFadeCompleted.revoke();
        try
        {
            if (m_backgroundFade) m_backgroundFade.Stop();
            ShellBackgroundPrevious().Source(nullptr);
            ShellBackgroundPrevious().Opacity(0);
            ShellBackgroundPrevious().Visibility(Visibility::Collapsed);
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        m_backgroundFade = nullptr;
    }

    void MainWindow::UpdateBackgroundOpacity()
    {
        // A theme change takes effect immediately, including during a crossfade.
        StopBackgroundTransition();
        ShellBackgroundImage().Opacity(BackgroundOpacity());
    }

    void MainWindow::SetBackground(ImageSource const& image, double brightness)
    {
        StopBackgroundTransition();
        const ImageSource previous = ShellBackgroundImage().Source();
        const double previousOpacity = ShellBackgroundImage().Opacity();
        m_backgroundBrightness = std::clamp(brightness, 0.0, 1.0);
        const double opacity = BackgroundOpacity();
        ShellBackgroundImage().Source(image);
        ShellBackgroundImage().Visibility(image ? Visibility::Visible : Visibility::Collapsed);
        ShellBackgroundImage().Opacity(opacity);
        if ((!previous && !image) || previous == image) return;

        try
        {
            if (!::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled()) return;
            if (previous)
            {
                ShellBackgroundPrevious().Source(previous);
                ShellBackgroundPrevious().Visibility(Visibility::Visible);
            }

            m_backgroundFade = Root().Resources().Lookup(box_value(L"ShellBackgroundTransition")).as<Storyboard>();
            const Timeline oldFade = m_backgroundFade.Children().GetAt(0);
            const Timeline newFade = m_backgroundFade.Children().GetAt(1);
            oldFade.as<DoubleAnimation>().From(box_value(previousOpacity).as<::winrt::Windows::Foundation::IReference<double>>());
            newFade.as<DoubleAnimation>().To(box_value(opacity).as<::winrt::Windows::Foundation::IReference<double>>());
            Storyboard::SetTarget(oldFade, ShellBackgroundPrevious());
            Storyboard::SetTarget(newFade, ShellBackgroundImage());
            m_backgroundFadeCompleted = m_backgroundFade.as<Timeline>().Completed(::winrt::auto_revoke,
                [weak = get_weak()](::winrt::Windows::Foundation::IInspectable const& sender,
                    ::winrt::Windows::Foundation::IInspectable const&)
                {
                    const ::winrt::com_ptr<MainWindow> self = weak.get();
                    if (!self || !self->m_backgroundFade || self->m_backgroundFade != sender.try_as<Storyboard>()) return;
                    self->m_backgroundFadeCompleted.revoke();
                    self->m_backgroundFade = nullptr;
                    self->ShellBackgroundPrevious().Source(nullptr);
                    self->ShellBackgroundPrevious().Visibility(Visibility::Collapsed);
                });
            m_backgroundFade.Begin();
        }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            StopBackgroundTransition();
        }
    }
}