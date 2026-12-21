#include "XamlWorkaround.h"
#include <wil/resource.h>
#include "UI/Xaml/Control/Dialog/AvatarCropContent.xaml.h"
#include "UI/Xaml/Control/Dialog/AvatarCropContent.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/Dialog/AvatarCropContent.g.cpp")
#include "UI/Xaml/Control/Dialog/AvatarCropContent.g.cpp"
#endif

import winrt.Microsoft.UI.Input;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import Osmium.Core.AvatarImage;

namespace winrt::Osmium::UI::Xaml::Control::Dialog::implementation
{
    using ::winrt::Microsoft::UI::Xaml::Controls::Canvas;
    using ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs;
    using ::winrt::Windows::Foundation::IInspectable;
    using ::Osmium::Core::AvatarCropSize;
    using ::Osmium::Core::AvatarViewportSize;

    void AvatarCropContent::InitializeComponent()
    {
        AvatarCropContentT::InitializeComponent();
        Viewport().CustomCursor(::winrt::Microsoft::UI::Input::InputSystemCursor::Create(
            ::winrt::Microsoft::UI::Input::InputSystemCursorShape::SizeAll));
    }

    void AvatarCropContent::SetEncodingError(::winrt::hstring const& message)
    {
        EncodingError().Text(message);
        EncodingError().Visibility(message.empty() ? ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed :
            ::winrt::Microsoft::UI::Xaml::Visibility::Visible);
    }

    ::winrt::Windows::Foundation::IAsyncAction AvatarCropContent::SetImageAsync(
        ::winrt::Windows::Graphics::Imaging::SoftwareBitmap bitmap)
    {
        [[maybe_unused]] const ::winrt::com_ptr<AvatarCropContent> lifetime = get_strong();
        ::winrt::Microsoft::UI::Xaml::Media::Imaging::SoftwareBitmapSource source;
        co_await source.SetBitmapAsync(bitmap);
        m_bitmap = bitmap;
        PreviewImage().Source(source);
        UpdatePreview();
    }

    ::winrt::Windows::Foundation::IAsyncOperation<::winrt::hstring> AvatarCropContent::CreateAvatarAsync()
    {
        if (!m_bitmap) throw ::winrt::hresult_illegal_method_call();
        const ::Osmium::Core::AvatarCrop crop{m_turns, m_scale, m_offsetX, m_offsetY};
        co_return co_await ::Osmium::Core::EncodeAvatarImageAsync(m_bitmap, crop);
    }

    void AvatarCropContent::UpdatePreview()
    {
        if (!m_bitmap) return;
        const double width = m_bitmap.PixelWidth(), height = m_bitmap.PixelHeight();
        const double rotatedWidth = m_turns % 2 ? height : width;
        const double rotatedHeight = m_turns % 2 ? width : height;
        m_scale = std::max(AvatarCropSize / rotatedWidth, AvatarCropSize / rotatedHeight) * m_zoom;
        const double maxX = std::max(0.0, (rotatedWidth * m_scale - AvatarCropSize) / 2);
        const double maxY = std::max(0.0, (rotatedHeight * m_scale - AvatarCropSize) / 2);
        m_offsetX = std::clamp(m_offsetX, -maxX, maxX);
        m_offsetY = std::clamp(m_offsetY, -maxY, maxY);
        const double displayWidth = width * m_scale, displayHeight = height * m_scale;
        PreviewImage().Width(displayWidth);
        PreviewImage().Height(displayHeight);
        Canvas::SetLeft(PreviewImage(), (AvatarViewportSize - displayWidth) / 2 + m_offsetX);
        Canvas::SetTop(PreviewImage(), (AvatarViewportSize - displayHeight) / 2 + m_offsetY);
        PreviewRotation().Angle(m_turns * 90.0);
    }

    void AvatarCropContent::Viewport_PointerPressed(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (!m_bitmap || m_pointerId) return;
        const ::winrt::Microsoft::UI::Input::PointerPoint pointer = args.GetCurrentPoint(Viewport());
        if (pointer.PointerDeviceType() == ::winrt::Microsoft::UI::Input::PointerDeviceType::Mouse &&
            !pointer.Properties().IsLeftButtonPressed()) return;
        const ::winrt::Windows::Foundation::Point point = pointer.Position();
        if (!Viewport().CapturePointer(args.Pointer())) return;
        DragGuides().Opacity(1);
        m_pointerId = args.Pointer().PointerId();
        m_dragX = point.X;
        m_dragY = point.Y;
        m_dragOffsetX = m_offsetX;
        m_dragOffsetY = m_offsetY;
        args.Handled(true);
    }

    void AvatarCropContent::Viewport_PointerMoved(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (!m_pointerId || *m_pointerId != args.Pointer().PointerId()) return;
        const ::winrt::Windows::Foundation::Point point = args.GetCurrentPoint(Viewport()).Position();
        m_offsetX = m_dragOffsetX + point.X - m_dragX;
        m_offsetY = m_dragOffsetY + point.Y - m_dragY;
        UpdatePreview();
        args.Handled(true);
    }

    void AvatarCropContent::Viewport_PointerReleased(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (!m_pointerId || *m_pointerId != args.Pointer().PointerId()) return;
        m_pointerId.reset();
        DragGuides().Opacity(0);
        Viewport().ReleasePointerCapture(args.Pointer());
        args.Handled(true);
    }

    void AvatarCropContent::Viewport_PointerCaptureLost(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (!m_pointerId || *m_pointerId != args.Pointer().PointerId()) return;
        m_pointerId.reset();
        DragGuides().Opacity(0);
    }

    void AvatarCropContent::ZoomAroundViewportPoint(double zoom, ::winrt::Windows::Foundation::Point const& point)
    {
        const double next = std::clamp(zoom, 1.0, 5.0);
        if (std::abs(next - m_zoom) < 0.0005) return;
        const double ratio = next / m_zoom;
        const double x = point.X - AvatarViewportSize / 2;
        const double y = point.Y - AvatarViewportSize / 2;
        m_offsetX = x - (x - m_offsetX) * ratio;
        m_offsetY = y - (y - m_offsetY) * ratio;
        m_zoom = next;
        {
            m_syncingSlider = true;
            const auto restore = wil::scope_exit([this] { m_syncingSlider = false; });
            ZoomSlider().Value(next);
        }
        UpdatePreview();
    }

    void AvatarCropContent::Viewport_DoubleTapped(IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const& args)
    {
        if (m_zoom > 1.05)
        {
            m_zoom = 1;
            m_offsetX = m_offsetY = 0;
            ZoomSlider().Value(1);
            UpdatePreview();
        }
        else ZoomAroundViewportPoint(2.2, args.GetPosition(Viewport()));
        args.Handled(true);
    }

    void AvatarCropContent::Viewport_PointerWheelChanged(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        const ::winrt::Microsoft::UI::Input::PointerPoint point = args.GetCurrentPoint(Viewport());
        const int delta = point.Properties().MouseWheelDelta();
        if (!delta) return;
        ZoomAroundViewportPoint(m_zoom * (delta > 0 ? 1.12 : 1.0 / 1.12), point.Position());
        args.Handled(true);
    }

    void AvatarCropContent::ZoomSlider_ValueChanged(IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const& args)
    {
        if (m_syncingSlider) return;
        constexpr float center = static_cast<float>(AvatarViewportSize / 2);
        ZoomAroundViewportPoint(args.NewValue(), {center, center});
    }

    void AvatarCropContent::Rotate_Click(IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        m_turns = (m_turns + 1) % 4;
        const double previousX = m_offsetX;
        m_offsetX = -m_offsetY;
        m_offsetY = previousX;
        UpdatePreview();
    }

    void AvatarCropContent::Reset_Click(IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        m_turns = 0;
        m_zoom = 1;
        m_offsetX = m_offsetY = 0;
        ZoomSlider().Value(1);
        UpdatePreview();
    }
}
