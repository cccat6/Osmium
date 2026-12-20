export module Osmium.UI.Xaml.Services.MessageDocumentPresentation;

import std;
import winrt.Microsoft.UI.Xaml.Controls;

export namespace Osmium::UI::Xaml::Services
{
    struct MessageImage final
    {
        ::winrt::Microsoft::UI::Xaml::Controls::Image image;
        ::winrt::Microsoft::UI::Xaml::Controls::Border loading;
        ::winrt::Microsoft::UI::Xaml::Controls::TextBlock fallback;
        std::wstring url;
    };
}
