#pragma once

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml.Controls;
import Osmium.Core.MessageCenterService;
import Osmium.UI.Xaml.Services.MessageDocumentPresentation;
#include "UI/Xaml/View/Windows/MessagePreviewWindow.g.h"

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    struct MessagePreviewWindow : MessagePreviewWindowT<MessagePreviewWindow>
    {
        MessagePreviewWindow();
        void Configure(hstring const& title, hstring const& publishedText, ::winrt::Microsoft::UI::Xaml::ElementTheme theme);
        void ShowFailure();
        void RefreshLocalizedLabels();
        void SetPublishedText(hstring const& value);
        void SetMessageText(hstring const& title, hstring const& preview, bool rejected);
        std::vector<::Osmium::UI::Xaml::Services::MessageImage> SetDocument(
            ::Osmium::Core::CenterDocument const& document, hstring const& preview, std::stop_token cancellation);

    private:
        bool m_failed{};
        bool m_hasDocument{};
    };
}

namespace winrt::Osmium::UI::Xaml::View::Windows::factory_implementation
{
    struct MessagePreviewWindow : MessagePreviewWindowT<MessagePreviewWindow, implementation::MessagePreviewWindow> {};
}
