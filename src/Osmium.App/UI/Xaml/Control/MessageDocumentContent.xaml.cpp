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
import winrt.Microsoft.UI.Xaml.Documents;
import winrt.Microsoft.UI.Xaml.Media;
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

    std::vector<MessageImage> MessageDocumentContent::SetDocument(::Osmium::Core::CenterDocument const& document)
    {
        DocumentBlocks().Children().Clear();
        m_sender = document.sender;
        m_layoutName = document.layoutName;
        m_accepted = document.accepted;
        RefreshLocalizedLabels();

        std::vector<MessageImage> images;
        for (const ::Osmium::Core::CenterBlock& block : document.blocks)
        {
            if (block.kind == L"rule")
            {
                Border rule;
                rule.Style(Resources().Lookup(box_value(L"MessageRuleStyle")).as<Style>());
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
                    loading.Style(Resources().Lookup(box_value(L"MessageImageLoadingStyle")).as<Style>());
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
        SenderText().Visibility(m_sender.empty() ? Visibility::Collapsed : Visibility::Visible);
        SenderText().Text(hstring{m_sender.empty() ? std::wstring{} :
            LocalizationService::GetString(L"MessageCenter_ShareSender") + L": " + m_sender});
        const bool shared = !m_layoutName.empty();
        ShareDescription().Visibility(shared ? Visibility::Visible : Visibility::Collapsed);
        ShareGuide().Visibility(shared ? Visibility::Visible : Visibility::Collapsed);
        if (shared)
        {
            ShareDescription().Text(hstring{LocalizationService::Format(L"MessageCenter_ShareBody", std::array{m_layoutName})});
            ShareGuide().Text(hstring{LocalizationService::GetString(m_accepted
                ? L"MessageCenter_ShareAccepted" : L"MessageCenter_ShareGuide")});
        }
    }
}
