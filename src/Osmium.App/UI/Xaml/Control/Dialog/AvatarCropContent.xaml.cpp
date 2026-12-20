#include "XamlWorkaround.h"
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

    AvatarCropContent::AvatarCropContent()
    {
        InitializeComponent();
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
        const ::winrt::Windows::Foundation::Point point = args.GetCurrentPoint(Viewport()).Position();
        if (!Viewport().CapturePointer(args.Pointer())) return;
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
        Viewport().ReleasePointerCapture(args.Pointer());
        args.Handled(true);
    }

    void AvatarCropContent::Viewport_PointerCaptureLost(IInspectable const&, PointerRoutedEventArgs const&)
    {
        m_pointerId.reset();
    }

    void AvatarCropContent::Viewport_PointerWheelChanged(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        const int delta = args.GetCurrentPoint(Viewport()).Properties().MouseWheelDelta();
        if (!delta) return;
        ZoomSlider().Value(std::clamp(m_zoom + (delta > 0 ? 0.1 : -0.1), 1.0, 5.0));
        args.Handled(true);
    }

    void AvatarCropContent::ZoomSlider_ValueChanged(IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const& args)
    {
        m_zoom = args.NewValue();
        UpdatePreview();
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
