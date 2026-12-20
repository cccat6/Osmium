#pragma once

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml;
#include "ViewModels/TouchLayoutPreviewEntry.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct TouchLayoutPreviewEntry : TouchLayoutPreviewEntryT<TouchLayoutPreviewEntry>
    {
        TouchLayoutPreviewEntry(double left, double top, double diameter, double opacity, hstring const& label)
            : m_left(left), m_top(top), m_diameter(diameter), m_opacity(opacity), m_label(label) {}

        double Left() const noexcept { return m_left; }
        double Top() const noexcept { return m_top; }
        double Diameter() const noexcept { return m_diameter; }
        ::winrt::Microsoft::UI::Xaml::CornerRadius Radius() const noexcept
        {
            const double radius = m_diameter / 2;
            return {radius, radius, radius, radius};
        }
        double Opacity() const noexcept { return m_opacity; }
        double FontSize() const noexcept { return std::clamp(m_diameter / 3, 7.0, 15.0); }
        hstring Label() const { return m_label; }

    private:
        double m_left, m_top, m_diameter, m_opacity;
        hstring m_label;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct TouchLayoutPreviewEntry : TouchLayoutPreviewEntryT<TouchLayoutPreviewEntry, implementation::TouchLayoutPreviewEntry> {};
}
