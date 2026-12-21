#pragma once

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.UI;
import winrt.Windows.System;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Shapes;
#include "UI/Xaml/Control/ColorPickerButton.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct ColorPickerButton : ColorPickerButtonT<ColorPickerButton>
    {
        void InitializeComponent();
        uint32_t Argb();
        void Argb(uint32_t value);
        static ::winrt::Microsoft::UI::Xaml::DependencyProperty ArgbProperty();
        hstring Header();
        void Header(hstring const& value);
        static ::winrt::Microsoft::UI::Xaml::DependencyProperty HeaderProperty();
        event_token PickerOpened(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void PickerOpened(event_token const& token) noexcept;
        event_token ColorCommitted(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void ColorCommitted(event_token const& token) noexcept;

        void OnFlyoutOpened(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Windows::Foundation::IInspectable const&);
        void OnFlyoutClosed(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Windows::Foundation::IInspectable const&);
        void OnSpectrumGotFocus(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSpectrumLostFocus(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnHueGotFocus(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnHueLostFocus(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSpectrumPointerPressed(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnSpectrumPointerMoved(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnSpectrumPointerReleased(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnSpectrumPointerCaptureLost(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnHuePointerPressed(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnHuePointerMoved(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnHuePointerReleased(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnHuePointerCaptureLost(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnSpectrumKeyDown(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const&);
        void OnHueKeyDown(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const&);
        void OnPickerHostSizeChanged(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::SizeChangedEventArgs const&);
        void OnHexTextChanged(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Controls::TextChangedEventArgs const&);
        void OnHexLostFocus(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        static void OnArgbChanged(::winrt::Microsoft::UI::Xaml::DependencyObject const&, ::winrt::Microsoft::UI::Xaml::DependencyPropertyChangedEventArgs const&);
        static void OnHeaderChanged(::winrt::Microsoft::UI::Xaml::DependencyObject const&, ::winrt::Microsoft::UI::Xaml::DependencyPropertyChangedEventArgs const&);
        void BuildPalette();
        void ApplyHeader();
        void ApplyColor(uint32_t color);
        void RefreshVisuals(uint32_t color, bool preview);
        void UpdateThumbPositions();
        void UpdateSpectrum(::winrt::Windows::Foundation::Point const& position);
        void UpdateHue(::winrt::Windows::Foundation::Point const& position);
        void CommitHsv();
        void SetHexText(hstring const& text);
        void OnPaletteClick(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        ::winrt::Microsoft::UI::Xaml::Media::SolidColorBrush m_hueBrush{nullptr}, m_previewBrush{nullptr}, m_buttonBrush{nullptr};
        std::vector<::winrt::Microsoft::UI::Xaml::Controls::Border> m_swatches;
        ::winrt::Microsoft::UI::Xaml::Style m_swatchStyle{nullptr}, m_selectedStyle{nullptr};
        double m_hue{}, m_saturation{}, m_value{};
        uint32_t m_openingColor{};
        int m_selectedSwatch{-1};
        bool m_syncing{}, m_updating{};
        std::optional<std::uint32_t> m_spectrumPointerId, m_huePointerId;
        event<::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable>> m_pickerOpened, m_colorCommitted;
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct ColorPickerButton : ColorPickerButtonT<ColorPickerButton, implementation::ColorPickerButton> {};
}
