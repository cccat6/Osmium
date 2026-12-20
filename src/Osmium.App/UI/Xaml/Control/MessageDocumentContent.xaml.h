#pragma once

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml.Controls;
import Osmium.Core.MessageCenterService;
import Osmium.UI.Xaml.Services.MessageDocumentPresentation;
#include "UI/Xaml/Control/MessageDocumentContent.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct MessageDocumentContent : MessageDocumentContentT<MessageDocumentContent>
    {
        MessageDocumentContent();
        std::vector<::Osmium::UI::Xaml::Services::MessageImage> SetDocument(::Osmium::Core::CenterDocument const& document);
        void RefreshLocalizedLabels();

    private:
        std::wstring m_sender;
        std::wstring m_layoutName;
        bool m_accepted{};
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct MessageDocumentContent : MessageDocumentContentT<MessageDocumentContent, implementation::MessageDocumentContent> {};
}
