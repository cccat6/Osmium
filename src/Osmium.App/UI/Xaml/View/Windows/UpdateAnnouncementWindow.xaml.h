#pragma once

import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
#include "UI/Xaml/View/Windows/UpdateAnnouncementWindow.g.h"

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    struct UpdateAnnouncementWindow : UpdateAnnouncementWindowT<UpdateAnnouncementWindow>
    {
        void Configure(hstring const& version, hstring const& build, hstring const& downloadUrl,
            ::winrt::Microsoft::UI::Xaml::ElementTheme theme);
        void RefreshLocalizedLabels();
        void Close_Click(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
    private:
        hstring m_version, m_build;
    };
}

namespace winrt::Osmium::UI::Xaml::View::Windows::factory_implementation
{
    struct UpdateAnnouncementWindow : UpdateAnnouncementWindowT<UpdateAnnouncementWindow, implementation::UpdateAnnouncementWindow> {};
}
