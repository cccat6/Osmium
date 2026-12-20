export module Osmium.UI.Xaml.Services.AccentResources;

import std;
import winrt.Microsoft.UI.Xaml;
import winrt.Windows.UI;

export namespace Osmium::UI::Xaml::Services
{
    winrt::Windows::UI::Color AccentColor(std::uint32_t argb) noexcept;
    std::uint32_t AccentArgb(winrt::Windows::UI::Color color) noexcept;
    winrt::Microsoft::UI::Xaml::ResourceDictionary CreateAccentResources(std::uint32_t argb);
}
