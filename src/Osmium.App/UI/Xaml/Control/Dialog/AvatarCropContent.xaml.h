#pragma once

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.Graphics.Imaging;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Microsoft.UI.Xaml.Controls.Primitives;
#include "UI/Xaml/Control/Dialog/AvatarCropContent.g.h"

namespace winrt::Osmium::UI::Xaml::Control::Dialog::implementation
{
    struct AvatarCropContent : AvatarCropContentT<AvatarCropContent>
    {
        void InitializeComponent();
        void SetEncodingError(::winrt::hstring const& message);
        ::winrt::Windows::Foundation::IAsyncAction SetImageAsync(::winrt::Windows::Graphics::Imaging::SoftwareBitmap bitmap);
        ::winrt::Windows::Foundation::IAsyncOperation<::winrt::hstring> CreateAvatarAsync();
        void Viewport_PointerPressed(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void Viewport_PointerMoved(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void Viewport_PointerReleased(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void Viewport_PointerCaptureLost(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void Viewport_DoubleTapped(::winrt::Windows::Foundation::IInspectable const&,
            ::winrt::Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const& args);
        void Viewport_PointerWheelChanged(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
        void ZoomSlider_ValueChanged(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const& args);
        void Rotate_Click(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Reset_Click(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        void UpdatePreview();
        void ZoomAroundViewportPoint(double zoom, ::winrt::Windows::Foundation::Point const& point);
        ::winrt::Windows::Graphics::Imaging::SoftwareBitmap m_bitmap{nullptr};
        int m_turns{};
        bool m_syncingSlider{};
        double m_zoom{1}, m_scale{1}, m_offsetX{}, m_offsetY{};
        double m_dragX{}, m_dragY{}, m_dragOffsetX{}, m_dragOffsetY{};
        std::optional<std::uint32_t> m_pointerId;
    };
}

namespace winrt::Osmium::UI::Xaml::Control::Dialog::factory_implementation
{
    struct AvatarCropContent : AvatarCropContentT<AvatarCropContent, implementation::AvatarCropContent> {};
}
