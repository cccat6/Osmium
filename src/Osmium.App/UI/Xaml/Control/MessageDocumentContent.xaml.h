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
        std::vector<::Osmium::UI::Xaml::Services::MessageImage> SetDocument(
            ::Osmium::Core::CenterDocument const& document, hstring const& preview, std::stop_token cancellation);
        void RefreshLocalizedLabels();

    private:
        std::wstring m_sender;
        std::wstring m_senderEmail;
        std::wstring m_layoutName;
        bool m_hasSender{};
        bool m_accepted{};
        winrt::fire_and_forget LoadSenderAvatar(std::wstring avatar, std::stop_token cancellation);
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct MessageDocumentContent : MessageDocumentContentT<MessageDocumentContent, implementation::MessageDocumentContent> {};
}
