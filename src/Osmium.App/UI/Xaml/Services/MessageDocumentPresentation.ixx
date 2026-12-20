export module Osmium.UI.Xaml.Services.MessageDocumentPresentation;

import std;
import winrt.Osmium.UI.Xaml.Control;

export namespace Osmium::UI::Xaml::Services
{
    struct MessageImage final
    {
        ::winrt::Osmium::UI::Xaml::Control::MessageImagePreview preview;
        std::wstring url;
    };
}
