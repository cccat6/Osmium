#include "XamlWorkaround.h"
#include <wil/resource.h>
#include "UI/Xaml/Control/ColorPickerButton.xaml.h"
#include "UI/Xaml/Control/ColorPickerButton.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/ColorPickerButton.g.cpp")
#include "UI/Xaml/Control/ColorPickerButton.g.cpp"
#endif

import winrt.Microsoft.UI.Input;
import winrt.Microsoft.UI.Xaml.Automation;
import winrt.Microsoft.UI.Xaml.Media;
import Osmium.Core.LocalizationService;
import Osmium.UI.Xaml.Services.AccentResources;

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    using namespace ::winrt::Microsoft::UI::Xaml;
    using namespace ::winrt::Microsoft::UI::Xaml::Controls;
    using namespace ::winrt::Microsoft::UI::Xaml::Input;
    using ::winrt::Microsoft::UI::Xaml::Media::SolidColorBrush;
    using ::winrt::Windows::Foundation::IInspectable;
    using ::winrt::Windows::Foundation::Point;
    using ::Osmium::UI::Xaml::Services::AccentArgb;
    using ::Osmium::UI::Xaml::Services::AccentColor;

    namespace
    {
        constexpr std::array<std::uint32_t, 16> Palette{
            0xff0078d7, 0xff00b7c3, 0xff00cc6a, 0xff107c10, 0xffffb900, 0xffff8c00, 0xffe81123, 0xffe3008c,
            0xff8764b8, 0xff5c2d91, 0xff6b69d6, 0xff8e8e93, 0xffb4b4b4, 0xffffffff, 0xff1f1f1f, 0xff000000};

        std::wstring Hex(std::uint32_t color)
        {
            return std::format(L"#{:06X}", color & 0xffffffu);
        }

        std::optional<std::uint32_t> ParseHex(std::wstring_view text)
        {
            const std::size_t first = text.find_first_not_of(L" \t\r\n");
            if (first == std::wstring_view::npos) return std::nullopt;
            text = text.substr(first, text.find_last_not_of(L" \t\r\n") - first + 1);
            if (text.front() == L'#') text.remove_prefix(1);
            if (text.size() != 3 && text.size() != 6) return std::nullopt;
            std::uint32_t color = 0xff000000u;
            std::uint32_t rgb{};
            for (wchar_t ch : text)
            {
                const int digit = ch >= L'0' && ch <= L'9' ? ch - L'0' :
                    ch >= L'a' && ch <= L'f' ? ch - L'a' + 10 :
                    ch >= L'A' && ch <= L'F' ? ch - L'A' + 10 : -1;
                if (digit < 0) return std::nullopt;
                rgb = (rgb << 4) | static_cast<std::uint32_t>(digit);
            }
            if (text.size() == 3)
            {
                const std::uint32_t r = (rgb >> 8) & 15u, g = (rgb >> 4) & 15u, b = rgb & 15u;
                rgb = (r * 0x110000u) | (g * 0x1100u) | (b * 0x11u);
            }
            return color | rgb;
        }

        void ToHsv(std::uint32_t color, double& hue, double& saturation, double& value)
        {
            const double r = ((color >> 16) & 255u) / 255.0;
            const double g = ((color >> 8) & 255u) / 255.0;
            const double b = (color & 255u) / 255.0;
            const double high = std::max({r, g, b}), low = std::min({r, g, b}), delta = high - low;
            hue = 0;
            if (delta > 0)
            {
                if (high == r) hue = 60 * std::fmod((g - b) / delta, 6.0);
                else if (high == g) hue = 60 * ((b - r) / delta + 2);
                else hue = 60 * ((r - g) / delta + 4);
                if (hue < 0) hue += 360;
            }
            saturation = high == 0 ? 0 : delta / high;
            value = high;
        }

        std::uint32_t FromHsv(double hue, double saturation, double value)
        {
            hue = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0);
            saturation = std::clamp(saturation, 0.0, 1.0);
            value = std::clamp(value, 0.0, 1.0);
            const double c = value * saturation, x = c * (1 - std::abs(std::fmod(hue / 60, 2.0) - 1)), m = value - c;
            double r{}, g{}, b{};
            if (hue < 60) { r = c; g = x; }
            else if (hue < 120) { r = x; g = c; }
            else if (hue < 180) { g = c; b = x; }
            else if (hue < 240) { g = x; b = c; }
            else if (hue < 300) { r = x; b = c; }
            else { r = c; b = x; }
            const auto channel = [m](double component)
            {
                return static_cast<std::uint32_t>(std::nearbyint(std::clamp((component + m) * 255, 0.0, 255.0)));
            };
            return 0xff000000u | (channel(r) << 16) | (channel(g) << 8) | channel(b);
        }
    }

    void ColorPickerButton::InitializeComponent()
    {
        ColorPickerButtonT::InitializeComponent();
        m_hueBrush = SolidColorBrush{};
        m_previewBrush = SolidColorBrush{};
        m_buttonBrush = SolidColorBrush{};
        HueBaseRect().Fill(m_hueBrush);
        PreviewSwatch().Background(m_previewBrush);
        ButtonSwatch().Background(m_buttonBrush);
        m_swatchStyle = Resources().Lookup(box_value(L"PaletteSwatchStyle")).as<::winrt::Microsoft::UI::Xaml::Style>();
        m_selectedStyle = Resources().Lookup(box_value(L"PaletteSwatchSelectedStyle")).as<::winrt::Microsoft::UI::Xaml::Style>();
        BuildPalette();
        ApplyColor(Argb());
    }

    DependencyProperty ColorPickerButton::ArgbProperty()
    {
        static const DependencyProperty property = DependencyProperty::Register(L"Argb", xaml_typename<std::uint32_t>(),
            xaml_typename<class_type>(), PropertyMetadata{box_value(std::uint32_t{0xff0078d7}), PropertyChangedCallback{&ColorPickerButton::OnArgbChanged}});
        return property;
    }

    std::uint32_t ColorPickerButton::Argb() { return unbox_value<std::uint32_t>(GetValue(ArgbProperty())); }
    void ColorPickerButton::Argb(std::uint32_t value)
    {
        if (Argb() != value) SetValue(ArgbProperty(), box_value(value));
    }

    DependencyProperty ColorPickerButton::HeaderProperty()
    {
        static const DependencyProperty property = DependencyProperty::Register(L"Header", xaml_typename<hstring>(),
            xaml_typename<class_type>(), PropertyMetadata{box_value(hstring{}), PropertyChangedCallback{&ColorPickerButton::OnHeaderChanged}});
        return property;
    }

    hstring ColorPickerButton::Header() { return unbox_value_or<hstring>(GetValue(HeaderProperty()), L""); }
    void ColorPickerButton::Header(hstring const& value) { SetValue(HeaderProperty(), box_value(value)); }

    void ColorPickerButton::OnArgbChanged(DependencyObject const& sender, DependencyPropertyChangedEventArgs const& args)
    {
        if (const class_type control = sender.try_as<class_type>())
        {
            ColorPickerButton* const self = get_self<ColorPickerButton>(control);
            if (!self->m_updating) self->ApplyColor(unbox_value<std::uint32_t>(args.NewValue()));
        }
    }

    void ColorPickerButton::OnHeaderChanged(DependencyObject const& sender, DependencyPropertyChangedEventArgs const&)
    {
        if (const class_type control = sender.try_as<class_type>()) get_self<ColorPickerButton>(control)->ApplyHeader();
    }

    event_token ColorPickerButton::PickerOpened(Windows::Foundation::EventHandler<IInspectable> const& handler) { return m_pickerOpened.add(handler); }
    void ColorPickerButton::PickerOpened(event_token const& token) noexcept { m_pickerOpened.remove(token); }
    event_token ColorPickerButton::ColorCommitted(Windows::Foundation::EventHandler<IInspectable> const& handler) { return m_colorCommitted.add(handler); }
    void ColorPickerButton::ColorCommitted(event_token const& token) noexcept { m_colorCommitted.remove(token); }

    void ColorPickerButton::ApplyHeader()
    {
        const hstring header = Header();
        ::winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(PickerButton(), header);
        ::winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(SpectrumFocusTarget(), header);
        ::winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(HueFocusTarget(), header);
    }

    void ColorPickerButton::ApplyColor(std::uint32_t color)
    {
        ToHsv(color, m_hue, m_saturation, m_value);
        RefreshVisuals(color, false);
    }

    void ColorPickerButton::RefreshVisuals(std::uint32_t color, bool preview)
    {
        m_hueBrush.Color(AccentColor(FromHsv(m_hue, 1, 1)));
        m_previewBrush.Color(AccentColor(color));
        const hstring hex{Hex(color)};
        PreviewHexText().Text(hex);
        const std::array<std::wstring, 3> rgb{
            std::to_wstring((color >> 16) & 255u), std::to_wstring((color >> 8) & 255u), std::to_wstring(color & 255u)};
        PreviewRgbText().Text(hstring{::Osmium::Core::LocalizationService::Format(L"Set_AccentRgbFmt", rgb)});
        if (HexBox().FocusState() == FocusState::Unfocused) SetHexText(hex);
        if (!preview)
        {
            m_buttonBrush.Color(AccentColor(color));
            ButtonHexText().Text(hex);
            int selected = -1;
            for (std::size_t i = 0; i < Palette.size(); ++i) if (Palette[i] == color) { selected = static_cast<int>(i); break; }
            if (selected != m_selectedSwatch)
            {
                if (m_selectedSwatch >= 0) m_swatches[static_cast<std::size_t>(m_selectedSwatch)].Style(m_swatchStyle);
                m_selectedSwatch = selected;
                if (selected >= 0) m_swatches[static_cast<std::size_t>(selected)].Style(m_selectedStyle);
            }
        }
        UpdateThumbPositions();
    }

    void ColorPickerButton::SetHexText(hstring const& text)
    {
        const bool syncing = std::exchange(m_syncing, true);
        const auto restore = wil::scope_exit([this, syncing] { m_syncing = syncing; });
        HexBox().Text(text);
    }

    void ColorPickerButton::CommitHsv()
    {
        const std::uint32_t color = FromHsv(m_hue, m_saturation, m_value);
        const bool updating = std::exchange(m_updating, true);
        const auto restore = wil::scope_exit([this, updating] { m_updating = updating; });
        Argb(color);
        RefreshVisuals(color, false);
    }

    void ColorPickerButton::BuildPalette()
    {
        constexpr int columns = 8;
        for (int i = 0; i < columns; ++i)
        {
            ColumnDefinition column;
            column.Width(GridLength{0, GridUnitType::Auto});
            PaletteGrid().ColumnDefinitions().Append(column);
        }
        for (int i = 0; i < 2; ++i)
        {
            RowDefinition row;
            row.Height(GridLength{0, GridUnitType::Auto});
            PaletteGrid().RowDefinitions().Append(row);
        }
        const ::winrt::Microsoft::UI::Xaml::Style buttonStyle = Resources().Lookup(box_value(L"PaletteButtonStyle")).as<::winrt::Microsoft::UI::Xaml::Style>();
        m_swatches.reserve(Palette.size());
        for (std::size_t i = 0; i < Palette.size(); ++i)
        {
            Border swatch;
            swatch.Style(m_swatchStyle);
            swatch.Background(SolidColorBrush{AccentColor(Palette[i])});
            Button button;
            button.Style(buttonStyle);
            button.Content(swatch);
            button.Tag(box_value(Palette[i]));
            ::winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(button, hstring{Hex(Palette[i])});
            button.Click({get_weak(), &ColorPickerButton::OnPaletteClick});
            Grid::SetColumn(button, static_cast<int>(i % columns));
            Grid::SetRow(button, static_cast<int>(i / columns));
            PaletteGrid().Children().Append(button);
            m_swatches.push_back(swatch);
        }
    }

    void ColorPickerButton::OnPaletteClick(IInspectable const& sender, RoutedEventArgs const&)
    {
        const Button button = sender.try_as<Button>();
        if (button && button.Tag()) Argb(unbox_value<std::uint32_t>(button.Tag()));
    }

    void ColorPickerButton::UpdateThumbPositions()
    {
        const double width = SpectrumCanvas().ActualWidth(), height = SpectrumCanvas().ActualHeight();
        if (width > 0 && height > 0)
        {
            Canvas::SetLeft(SpectrumThumb(), std::clamp(m_saturation, 0.0, 1.0) * width - SpectrumThumb().Width() / 2);
            Canvas::SetTop(SpectrumThumb(), (1 - std::clamp(m_value, 0.0, 1.0)) * height - SpectrumThumb().Height() / 2);
        }
        const double hueWidth = HueCanvas().ActualWidth(), hueHeight = HueCanvas().ActualHeight();
        if (hueWidth > 0 && hueHeight > 0)
        {
            Canvas::SetLeft(HueThumb(), std::clamp(m_hue / 360, 0.0, 1.0) * hueWidth - HueThumb().Width() / 2);
            Canvas::SetTop(HueThumb(), (hueHeight - HueThumb().Height()) / 2);
        }
    }

    void ColorPickerButton::UpdateSpectrum(Point const& position)
    {
        const double width = SpectrumCanvas().ActualWidth(), height = SpectrumCanvas().ActualHeight();
        if (width <= 0 || height <= 0) return;
        m_saturation = std::clamp(position.X / width, 0.0, 1.0);
        m_value = 1 - std::clamp(position.Y / height, 0.0, 1.0);
        RefreshVisuals(FromHsv(m_hue, m_saturation, m_value), true);
    }

    void ColorPickerButton::UpdateHue(Point const& position)
    {
        const double width = HueCanvas().ActualWidth();
        if (width <= 0) return;
        m_hue = std::clamp(position.X / width, 0.0, 1.0) * 360;
        RefreshVisuals(FromHsv(m_hue, m_saturation, m_value), true);
    }

    void ColorPickerButton::OnFlyoutOpened(IInspectable const&, IInspectable const&)
    {
        m_pickerOpened(*this, nullptr);
        m_openingColor = Argb();
        ApplyHeader();
        ApplyColor(m_openingColor);
    }

    void ColorPickerButton::OnFlyoutClosed(IInspectable const&, IInspectable const&)
    {
        if (m_spectrumPointerId || m_huePointerId)
        {
            m_spectrumPointerId.reset();
            m_huePointerId.reset();
            CommitHsv();
        }
        if (const std::optional<std::uint32_t> color = ParseHex(std::wstring_view(HexBox().Text()))) Argb(*color);
        SetHexText(hstring{Hex(Argb())});
        if (Argb() != m_openingColor) m_colorCommitted(*this, nullptr);
    }

    void ColorPickerButton::OnSpectrumGotFocus(IInspectable const&, RoutedEventArgs const&) { SpectrumFocusRing().Opacity(1); }
    void ColorPickerButton::OnSpectrumLostFocus(IInspectable const&, RoutedEventArgs const&) { SpectrumFocusRing().Opacity(0); }
    void ColorPickerButton::OnHueGotFocus(IInspectable const&, RoutedEventArgs const&) { HueFocusRing().Opacity(1); }
    void ColorPickerButton::OnHueLostFocus(IInspectable const&, RoutedEventArgs const&) { HueFocusRing().Opacity(0); }

    void ColorPickerButton::OnSpectrumPointerPressed(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_spectrumPointerId || !SpectrumCanvas().CapturePointer(args.Pointer())) return;
        m_spectrumPointerId = args.Pointer().PointerId();
        SpectrumFocusTarget().Focus(FocusState::Pointer);
        UpdateSpectrum(args.GetCurrentPoint(SpectrumCanvas()).Position());
        args.Handled(true);
    }
    void ColorPickerButton::OnSpectrumPointerMoved(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_spectrumPointerId && *m_spectrumPointerId == args.Pointer().PointerId())
        {
            UpdateSpectrum(args.GetCurrentPoint(SpectrumCanvas()).Position());
            args.Handled(true);
        }
    }
    void ColorPickerButton::OnSpectrumPointerReleased(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (!m_spectrumPointerId || *m_spectrumPointerId != args.Pointer().PointerId()) return;
        m_spectrumPointerId.reset();
        SpectrumCanvas().ReleasePointerCapture(args.Pointer());
        CommitHsv();
        args.Handled(true);
    }
    void ColorPickerButton::OnSpectrumPointerCaptureLost(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_spectrumPointerId && *m_spectrumPointerId == args.Pointer().PointerId())
        {
            m_spectrumPointerId.reset();
            CommitHsv();
        }
    }
    void ColorPickerButton::OnHuePointerPressed(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_huePointerId || !HueCanvas().CapturePointer(args.Pointer())) return;
        m_huePointerId = args.Pointer().PointerId();
        HueFocusTarget().Focus(FocusState::Pointer);
        UpdateHue(args.GetCurrentPoint(HueCanvas()).Position());
        args.Handled(true);
    }
    void ColorPickerButton::OnHuePointerMoved(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_huePointerId && *m_huePointerId == args.Pointer().PointerId())
        {
            UpdateHue(args.GetCurrentPoint(HueCanvas()).Position());
            args.Handled(true);
        }
    }
    void ColorPickerButton::OnHuePointerReleased(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (!m_huePointerId || *m_huePointerId != args.Pointer().PointerId()) return;
        m_huePointerId.reset();
        HueCanvas().ReleasePointerCapture(args.Pointer());
        CommitHsv();
        args.Handled(true);
    }
    void ColorPickerButton::OnHuePointerCaptureLost(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_huePointerId && *m_huePointerId == args.Pointer().PointerId())
        {
            m_huePointerId.reset();
            CommitHsv();
        }
    }

    void ColorPickerButton::OnSpectrumKeyDown(IInspectable const&, KeyRoutedEventArgs const& args)
    {
        using ::winrt::Windows::System::VirtualKey;
        switch (args.Key())
        {
        case VirtualKey::Left: m_saturation = std::clamp(m_saturation - 0.01, 0.0, 1.0); break;
        case VirtualKey::Right: m_saturation = std::clamp(m_saturation + 0.01, 0.0, 1.0); break;
        case VirtualKey::Up: m_value = std::clamp(m_value + 0.01, 0.0, 1.0); break;
        case VirtualKey::Down: m_value = std::clamp(m_value - 0.01, 0.0, 1.0); break;
        default: return;
        }
        CommitHsv();
        args.Handled(true);
    }

    void ColorPickerButton::OnHueKeyDown(IInspectable const&, KeyRoutedEventArgs const& args)
    {
        using ::winrt::Windows::System::VirtualKey;
        if (args.Key() == VirtualKey::Left) m_hue = std::fmod(m_hue + 359, 360);
        else if (args.Key() == VirtualKey::Right) m_hue = std::fmod(m_hue + 1, 360);
        else return;
        CommitHsv();
        args.Handled(true);
    }

    void ColorPickerButton::OnPickerHostSizeChanged(IInspectable const&, SizeChangedEventArgs const&) { UpdateThumbPositions(); }
    void ColorPickerButton::OnHexTextChanged(IInspectable const&, TextChangedEventArgs const&)
    {
        if (!m_syncing)
            if (const std::optional<std::uint32_t> color = ParseHex(std::wstring_view(HexBox().Text()))) Argb(*color);
    }
    void ColorPickerButton::OnHexLostFocus(IInspectable const&, RoutedEventArgs const&)
    {
        if (const std::optional<std::uint32_t> color = ParseHex(std::wstring_view(HexBox().Text()))) Argb(*color);
        SetHexText(hstring{Hex(Argb())});
    }
}