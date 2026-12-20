module Osmium.UI.Xaml.Services.AccentResources;

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Windows.Foundation.Collections;

namespace Osmium::UI::Xaml::Services
{
    namespace
    {
        using winrt::Windows::UI::Color;
        using winrt::Microsoft::UI::Xaml::ResourceDictionary;

        Color Mix(Color source, std::uint8_t target, double amount) noexcept
        {
            const auto channel = [=](std::uint8_t value)
            {
                return static_cast<std::uint8_t>(std::round(value + (target - value) * amount));
            };
            return Color{255, channel(source.R), channel(source.G), channel(source.B)};
        }

        double Luminance(Color color) noexcept
        {
            const auto linear = [](std::uint8_t channel)
            {
                const double value = channel / 255.0;
                return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * linear(color.R) + 0.7152 * linear(color.G) + 0.0722 * linear(color.B);
        }

        Color ReadableAccent(Color seed, bool dark) noexcept
        {
            Color color = seed;
            for (int step = 1; step <= 32; ++step)
            {
                const double luminance = Luminance(color);
                if (dark ? luminance >= 0.36 : luminance <= 0.17) break;
                color = Mix(seed, dark ? 255 : 0, step / 32.0);
            }
            return color;
        }

        ResourceDictionary BuildAccent(Color seed, bool dark)
        {
            using winrt::box_value;
            using winrt::Microsoft::UI::Xaml::Media::SolidColorBrush;
            ResourceDictionary resources;
            const auto put = [&](wchar_t const* key, winrt::Windows::Foundation::IInspectable const& value)
            {
                resources.Insert(box_value(key), value);
            };
            const auto brush = [&](wchar_t const* key, Color color, double opacity = 1)
            {
                SolidColorBrush value{color};
                value.Opacity(opacity);
                put(key, value);
            };
            const Color accent = ReadableAccent(seed, dark);
            const Color text = dark ? Color{255, 0, 0, 0} : Color{255, 255, 255, 255};
            put(L"SystemAccentColor", box_value(seed));
            constexpr std::array<wchar_t const*, 3> lightKeys{L"SystemAccentColorLight1", L"SystemAccentColorLight2", L"SystemAccentColorLight3"};
            constexpr std::array<wchar_t const*, 3> darkKeys{L"SystemAccentColorDark1", L"SystemAccentColorDark2", L"SystemAccentColorDark3"};
            for (std::size_t i = 0; i < lightKeys.size(); ++i)
            {
                const double amount = 0.15 * static_cast<double>(i + 1);
                put(lightKeys[i], box_value(Mix(seed, 255, amount)));
                put(darkKeys[i], box_value(Mix(seed, 0, amount)));
            }
            put(L"OsmiumAccentColor", box_value(accent));
            put(L"OsmiumSidebarAccentColor", box_value(accent));
            brush(L"OsmiumAccentBrush", accent);
            brush(L"OsmiumBrandBrush", accent);
            brush(L"AccentTextFillColorPrimaryBrush", accent);
            brush(L"AccentTextFillColorSecondaryBrush", accent, 0.9);
            brush(L"AccentTextFillColorTertiaryBrush", accent, 0.8);
            brush(L"AccentFillColorSelectedTextBackgroundBrush", accent);
            brush(L"TextOnAccentFillColorPrimaryBrush", text);
            brush(L"TextOnAccentFillColorSecondaryBrush", text, 0.8);
            brush(L"AccentFillColorDefaultBrush", accent);
            brush(L"AccentFillColorSecondaryBrush", accent, 0.9);
            brush(L"AccentFillColorTertiaryBrush", accent, 0.8);
            brush(L"AccentAAFillColorDefaultBrush", accent);
            brush(L"AccentAAFillColorSecondaryBrush", accent, 0.9);
            brush(L"AccentAAFillColorTertiaryBrush", accent, 0.8);
            return resources;
        }
    }

    winrt::Windows::UI::Color AccentColor(std::uint32_t argb) noexcept
    {
        return {255, static_cast<std::uint8_t>(argb >> 16), static_cast<std::uint8_t>(argb >> 8), static_cast<std::uint8_t>(argb)};
    }

    std::uint32_t AccentArgb(winrt::Windows::UI::Color color) noexcept
    {
        return 0xff000000u | (static_cast<std::uint32_t>(color.R) << 16) |
            (static_cast<std::uint32_t>(color.G) << 8) | color.B;
    }

    winrt::Microsoft::UI::Xaml::ResourceDictionary CreateAccentResources(std::uint32_t argb)
    {
        using winrt::box_value;
        winrt::Microsoft::UI::Xaml::ResourceDictionary resources;
        resources.ThemeDictionaries().Insert(box_value(L"Light"), BuildAccent(AccentColor(argb), false));
        resources.ThemeDictionaries().Insert(box_value(L"Dark"), BuildAccent(AccentColor(argb), true));
        return resources;
    }
}
