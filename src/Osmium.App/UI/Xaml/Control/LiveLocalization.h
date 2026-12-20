#pragma once

import winrt_base;
import winrt.Microsoft.UI.Xaml;
#include "UI/Xaml/Control/LiveLocalization.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct LiveLocalization : LiveLocalizationT<LiveLocalization>
    {
        static Microsoft::UI::Xaml::DependencyProperty KeyProperty();
        static hstring GetKey(Microsoft::UI::Xaml::DependencyObject const& target);
        static void SetKey(Microsoft::UI::Xaml::DependencyObject const& target, hstring const& value);
        static bool Refresh(hstring const& language);
    private:
        static void KeyChanged(Microsoft::UI::Xaml::DependencyObject const& target,
            Microsoft::UI::Xaml::DependencyPropertyChangedEventArgs const& args);
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct LiveLocalization : LiveLocalizationT<LiveLocalization, implementation::LiveLocalization> {};
}
