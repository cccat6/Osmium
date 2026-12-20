#pragma once

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Controls.Primitives;

#include "UI/Xaml/Control/VolumeSliderMenuItem.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct VolumeSliderMenuItem : VolumeSliderMenuItemT<VolumeSliderMenuItem>
    {
        VolumeSliderMenuItem();
        double Volume();
        void Volume(double value);
        ::winrt::hstring ValueLabel();
        void ValueLabel(::winrt::hstring const& value);
        ::winrt::event_token VolumeChanged(::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventHandler const& handler);
        void VolumeChanged(::winrt::event_token const& token) noexcept;
        void OnApplyTemplate();

    private:
        void SetSliderValue();
        void OnSliderValueChanged(::winrt::Windows::Foundation::IInspectable const& sender, ::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const& args);
        ::winrt::Microsoft::UI::Xaml::Controls::Slider m_slider{nullptr};
        ::winrt::Microsoft::UI::Xaml::Controls::TextBlock m_valueText{nullptr};
        ::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBase::ValueChanged_revoker m_sliderChanged;
        ::winrt::event<::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventHandler> m_volumeChanged;
        double m_volume{100};
        ::winrt::hstring m_valueLabel{L"100%"};
        bool m_syncingValue{};
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct VolumeSliderMenuItem : VolumeSliderMenuItemT<VolumeSliderMenuItem, implementation::VolumeSliderMenuItem> {};
}
