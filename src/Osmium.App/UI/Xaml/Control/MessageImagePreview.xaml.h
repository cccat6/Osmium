#pragma once

import winrt_base;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
#include "UI/Xaml/Control/MessageImagePreview.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct MessageImagePreview : MessageImagePreviewT<MessageImagePreview>
    {
        MessageImagePreview();
        void SetDescription(hstring const& description);
        void SetImage(::winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage const& image);
        void ShowFailure();
        void RefreshLocalizedLabels();
        void Preview_Loaded(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Preview_Unloaded(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        void StopPulse() noexcept;
        hstring m_description;
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_pulse{nullptr};
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct MessageImagePreview : MessageImagePreviewT<MessageImagePreview, implementation::MessageImagePreview> {};
}
