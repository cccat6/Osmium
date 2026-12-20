#include "XamlWorkaround.h"
#include "UI/Xaml/Control/MessageDocumentContent.xaml.h"
#include "UI/Xaml/Control/MessageDocumentContent.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/MessageDocumentContent.g.cpp")
#include "UI/Xaml/Control/MessageDocumentContent.g.cpp"
#endif

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.UI.Text;
import winrt.Windows.Security.Cryptography;
import winrt.Windows.Storage.Streams;
import winrt.Microsoft.UI.Xaml.Documents;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import winrt.Microsoft.UI.Xaml.Automation;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;
    using namespace Microsoft::UI::Xaml::Documents;
    using ::Osmium::Core::LocalizationService;
    using ::Osmium::UI::Xaml::Services::MessageImage;

    namespace
    {
        std::optional<::winrt::Windows::Foundation::Uri> MessageHttpsUri(std::wstring_view value)
        {
            if (value.size() > 2048 || !value.starts_with(L"https://")) return std::nullopt;
            try
            {
                const ::winrt::Windows::Foundation::Uri uri{hstring{value}};
                if (uri.SchemeName() != L"https" || uri.Host().empty() ||
                    !uri.UserName().empty() || !uri.Password().empty()) return std::nullopt;
                return uri;
            }
            catch (const ::winrt::hresult_error&) { return std::nullopt; }
        }
    }

    MessageDocumentContent::MessageDocumentContent()
    {
        InitializeComponent();
    }

    std::vector<MessageImage> MessageDocumentContent::SetDocument(
        ::Osmium::Core::CenterDocument const& document, hstring const& preview, std::stop_token cancellation)
    {
        DocumentBlocks().Children().Clear();
        m_sender = document.sender;
        m_senderEmail = document.senderEmail;
        m_hasSender = document.hasSender;
        m_layoutName = document.layoutName.empty() ? std::wstring(preview) : document.layoutName;
        m_accepted = document.accepted;
        SenderPicture().ProfilePicture(nullptr);
        RefreshLocalizedLabels();
        if (m_hasSender && !document.senderAvatar.empty()) LoadSenderAvatar(document.senderAvatar, cancellation);

        std::vector<MessageImage> images;
        // Shared-layout messages display the sender card and guidance instead of body blocks.
        if (m_hasSender) return images;
        for (const ::Osmium::Core::CenterBlock& block : document.blocks)
        {
            if (block.kind == L"rule")
            {
                Border rule;
                rule.Style(Resources().Lookup(box_value(L"MessageRuleStyle")).as<::winrt::Microsoft::UI::Xaml::Style>());
                DocumentBlocks().Children().Append(rule);
                continue;
            }
            // Paragraphs are created per block because the document contains variable inline formatting.
            const auto makeParagraph = [&block]
            {
                TextBlock paragraph;
                paragraph.TextWrapping(TextWrapping::Wrap);
                paragraph.IsTextSelectionEnabled(true);
                paragraph.Margin(Thickness{static_cast<double>(std::clamp(block.indent, 0, 8) * 16 +
                    (block.kind == L"quote" ? 12 : 0)), 0, 0, 0});
                paragraph.FontSize(block.kind == L"heading" ? (block.level <= 2 ? 21 : 17) : 14);
                if (block.kind == L"heading" || block.kind == L"code")
                    paragraph.FontWeight(::winrt::Windows::UI::Text::FontWeight{600});
                if (block.kind == L"quote") paragraph.FontStyle(::winrt::Windows::UI::Text::FontStyle::Italic);
                return paragraph;
            };
            TextBlock paragraph = makeParagraph();
            if (!block.marker.empty())
            {
                Run marker;
                marker.Text(hstring{block.marker + L"  "});
                paragraph.Inlines().Append(marker);
            }
            for (const ::Osmium::Core::CenterRun& part : block.runs)
            {
                if (const std::optional<::winrt::Windows::Foundation::Uri> uri = MessageHttpsUri(part.image))
                {
                    if (paragraph.Inlines().Size()) DocumentBlocks().Children().Append(paragraph);
                    Image image;
                    image.MaxHeight(520);
                    image.MaxWidth(640);
                    image.HorizontalAlignment(HorizontalAlignment::Left);
                    image.Visibility(Visibility::Collapsed);
                    if (!part.text.empty())
                        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(image, hstring{part.text});
                    Border loading;
                    loading.Style(Resources().Lookup(box_value(L"MessageImageLoadingStyle")).as<::winrt::Microsoft::UI::Xaml::Style>());
                    TextBlock fallback;
                    fallback.TextWrapping(TextWrapping::Wrap);
                    fallback.Text(hstring{part.text.empty() ? LocalizationService::GetString(L"MessageCenter_ImageFailed") : part.text});
                    fallback.Visibility(Visibility::Collapsed);
                    DocumentBlocks().Children().Append(image);
                    DocumentBlocks().Children().Append(loading);
                    DocumentBlocks().Children().Append(fallback);
                    images.push_back({image, loading, fallback, std::wstring(uri->AbsoluteUri())});
                    paragraph = makeParagraph();
                    continue;
                }
                Run run;
                run.Text(hstring{part.text});
                if (part.bold) run.FontWeight(::winrt::Windows::UI::Text::FontWeight{700});
                else if (part.code) run.FontWeight(::winrt::Windows::UI::Text::FontWeight{600});
                if (part.italic) run.FontStyle(::winrt::Windows::UI::Text::FontStyle::Italic);
                if (const std::optional<::winrt::Windows::Foundation::Uri> uri = MessageHttpsUri(part.link))
                {
                    Hyperlink link;
                    link.NavigateUri(*uri);
                    link.Inlines().Append(run);
                    paragraph.Inlines().Append(link);
                }
                else paragraph.Inlines().Append(run);
            }
            if (paragraph.Inlines().Size()) DocumentBlocks().Children().Append(paragraph);
        }
        return images;
    }

    void MessageDocumentContent::RefreshLocalizedLabels()
    {
        SenderPanel().Visibility(m_hasSender ? Visibility::Visible : Visibility::Collapsed);
        const std::wstring name = m_sender.empty() ? LocalizationService::GetString(L"MessageCenter_ShareSender") : m_sender;
        SenderPicture().DisplayName(hstring{name});
        SenderName().Text(hstring{name});
        SenderEmail().Text(hstring{m_senderEmail.empty() ? LocalizationService::GetString(L"Acc_EmailUnbound") : m_senderEmail});
        const bool shared = m_hasSender;
        ShareDescription().Visibility(shared ? Visibility::Visible : Visibility::Collapsed);
        ShareGuide().Visibility(shared ? Visibility::Visible : Visibility::Collapsed);
        if (shared)
        {
            ShareDescription().Text(hstring{LocalizationService::Format(L"MessageCenter_ShareBody", std::array{m_layoutName})});
            ShareGuide().Text(hstring{LocalizationService::GetString(m_accepted
                ? L"MessageCenter_ShareAccepted" : L"MessageCenter_ShareGuide")});
        }
    }

    winrt::fire_and_forget MessageDocumentContent::LoadSenderAvatar(std::wstring avatar, std::stop_token cancellation)
    {
        [[maybe_unused]] const ::winrt::com_ptr<MessageDocumentContent> lifetime = get_strong();
        const std::wstring_view data(avatar);
        const std::size_t comma = data.find(L',');
        if (data.size() > 92000 || comma == std::wstring_view::npos || cancellation.stop_requested()) co_return;
        const std::wstring_view type = data.substr(0, comma);
        if (type != L"data:image/png;base64" && type != L"data:image/jpeg;base64" && type != L"data:image/webp;base64") co_return;
        try
        {
            const ::winrt::Windows::Storage::Streams::IBuffer bytes =
                ::winrt::Windows::Security::Cryptography::CryptographicBuffer::DecodeFromBase64String(hstring{data.substr(comma + 1)});
            if (bytes.Length() < 16 || bytes.Length() > 65536) co_return;
            ::winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
            ::winrt::Windows::Storage::Streams::DataWriter writer(stream.GetOutputStreamAt(0));
            writer.WriteBuffer(bytes);
            co_await writer.StoreAsync();
            writer.DetachStream();
            co_await stream.FlushAsync();
            if (cancellation.stop_requested()) co_return;
            stream.Seek(0);
            ::winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage image;
            image.DecodePixelWidth(144);
            co_await image.SetSourceAsync(stream);
            if (!cancellation.stop_requested()) SenderPicture().ProfilePicture(image);
        }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW((L"Could not display message sender avatar: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
        catch (const std::exception& error)
        {
            OutputDebugStringA(error.what());
        }
    }
}
