module;

#include "XamlWorkaround.h"
#include "UI/Shell/NotifyIconXamlHostWindow.xaml.h"

module Osmium.App;

import std;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Documents;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import winrt.Windows.Foundation;
import winrt.Windows.Globalization.DateTimeFormatting;
import winrt.Windows.Storage.Streams;
import winrt.Windows.UI.Text;
import Osmium.Core.LocalizationService;
import Osmium.Core.MessageCenterService;
import Osmium.Core.ImageDownload;
import Osmium.Core.LoggingService;
import winrt.Osmium.ViewModels;

namespace winrt::Osmium::implementation
{
    using ::Osmium::Core::LocalizationService;

    namespace
    {
        std::wstring MessagePublishedText(std::int64_t milliseconds,
            ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter const& formatter)
        {
            if (!formatter || milliseconds <= 0 || milliseconds > 253402300799999LL) return {};
            try
            {
                const std::chrono::sys_time<std::chrono::milliseconds> utc{std::chrono::milliseconds{milliseconds}};
                const ::winrt::clock::time_point time = ::winrt::clock::from_sys(utc);
                const ::winrt::Windows::Foundation::DateTime date{
                    std::chrono::duration_cast<::winrt::clock::duration>(time.time_since_epoch())};
                return std::wstring(formatter.Format(date));
            }
            catch (const ::winrt::hresult_error& error)
            {
                OutputDebugStringW((L"Could not format message time: " + std::wstring(error.message()) + L"\r\n").c_str());
                return {};
            }
        }

        struct CancelMessageImages final
        {
            std::stop_source source;
            ~CancelMessageImages() { source.request_stop(); }
        };

        std::optional<winrt::Windows::Foundation::Uri> MessageHttpsUri(std::wstring_view value)
        {
            if (value.size() > 2048 || !value.starts_with(L"https://")) return std::nullopt;
            try
            {
                const winrt::Windows::Foundation::Uri uri{hstring(value)};
                if (uri.SchemeName() != L"https" || uri.Host().empty() ||
                    !uri.UserName().empty() || !uri.Password().empty()) return std::nullopt;
                return uri;
            }
            catch (winrt::hresult_error const&) { return std::nullopt; }
        }
    }

    void App::RenderMessageCenter()
    {
        if (!m_messageCenter || !m_messageCenterViewModel) return;
        const std::span<const ::Osmium::Core::CenterMessage> messages = m_messageCenter->Messages();
        const auto entries = m_messageCenterViewModel.Messages();
        ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter formatter{nullptr};
        try { formatter = ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter{L"shortdate shorttime"}; }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not initialize message date formatting: " + ::winrt::to_string(error.message()));
        }
        const std::wstring unreadFormat = LocalizationService::GetString(L"MessageCenter_UnreadTitleFmt");
        std::uint32_t index{};
        for (const ::Osmium::Core::CenterMessage& message : messages)
        {
            const hstring id{std::to_wstring(message.id)};
            const hstring title{message.title};
            const hstring preview{message.preview};
            const hstring published{MessagePublishedText(message.publishedAt, formatter)};
            const bool unread = m_messageCenter->IsUnread(message.id);
            const hstring accessibleTitle{unread ? LocalizationService::FormatText(unreadFormat, std::array{message.title}) : message.title};
            if (index < entries.Size())
            {
                const ::winrt::Osmium::ViewModels::MessageCenterEntry current = entries.GetAt(index);
                if (current.Id() != id || current.Title() != title || current.Preview() != preview ||
                    current.PublishedText() != published || current.AccessibleTitle() != accessibleTitle || current.Unread() != unread)
                    entries.SetAt(index, ::winrt::Osmium::ViewModels::MessageCenterEntry{id, title, preview, published, accessibleTitle, unread});
            }
            else entries.Append(::winrt::Osmium::ViewModels::MessageCenterEntry{id, title, preview, published, accessibleTitle, unread});
            ++index;
        }
        while (entries.Size() > index) entries.RemoveAtEnd();
        m_messageCenterViewModel.HasMore(!m_messageCenter->Cursor().empty());
        m_messageCenterViewModel.CanMarkAllRead(m_messageCenter->HasUnread());
        m_messageCenterViewModel.HasNew(m_messageCenter->HasNew());
    }

    winrt::fire_and_forget App::RefreshMessageCenter(bool append, bool acknowledge)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_messageCenter) co_return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        m_messageCenterScope = scope;
        m_nextMessageCenterRefresh = std::chrono::steady_clock::now() + std::chrono::minutes(5);
        const std::wstring cursor = append ? m_messageCenter->Cursor() : std::wstring{};
        if (append && cursor.empty()) co_return;
        const std::uint64_t request = ++m_messageCenterRequest;
        const bool chinese = LocalizationService::ActiveLanguage().starts_with(L"zh");
        if (acknowledge) m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_Loading")));
        RenderMessageCenter();
        const winrt::apartment_context uiThread;
        std::optional<::Osmium::Core::CenterPage> page;
        co_await winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            page = m_messageCenter->FetchPage(scope, cursor, chinese);
        }
        catch (winrt::hresult_error const&) { page.reset(); }
        catch (std::exception const&) { page.reset(); }
        co_await uiThread;
        if (m_exiting || request != m_messageCenterRequest || !m_messageCenter->IsCurrent(scope)) co_return;
        try
        {
            if (!page)
            {
                if (acknowledge) m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_Failed")));
                co_return;
            }
            m_messageCenter->ApplyPage(scope, std::move(*page), append, acknowledge);
            if (!append)
            {
                const std::optional<::Osmium::Core::CenterMessage> notification = m_messageCenter->TakeNotification();
                if (notification && m_trayIcon)
                    winrt::get_self<winrt::Osmium::UI::Shell::implementation::NotifyIconXamlHostWindow>(m_trayIcon)
                        ->ShowNotification(hstring(notification->title), hstring(notification->preview));
            }
            RenderMessageCenter();
            m_messageCenterViewModel.Status(m_messageCenter->Messages().empty()
                ? hstring(LocalizationService::GetString(L"MessageCenter_Empty")) : hstring{});
            SyncMessageCenterReads();
        }
        catch (std::exception const& error)
        {
            m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_Failed")));
            if (m_logging) m_logging->Warn(error.what());
        }
        catch (winrt::hresult_error const& error)
        {
            m_messageCenterViewModel.Status(error.message());
        }
    }

    winrt::fire_and_forget App::SyncMessageCenterReads()
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_messageCenter || m_messageCenterSyncing) co_return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        if (scope.userId.empty()) co_return;
        m_messageCenterSyncing = true;
        int retrySeconds = 3;
        while (!m_exiting && m_messageCenter->IsCurrent(scope))
        {
            const ::Osmium::Core::CenterReadBatch batch = m_messageCenter->PendingReads();
            if (batch.Empty()) break;
            const winrt::apartment_context uiThread;
            std::optional<::Osmium::Core::CenterReadProgress> progress;
            co_await winrt::resume_background();
            try
            {
                const WorkerApartment apartment;
                progress = m_messageCenter->SyncReads(scope, batch);
            }
            catch (winrt::hresult_error const&) { progress.reset(); }
            catch (std::exception const&) { progress.reset(); }
            co_await uiThread;
            if (m_exiting || !m_messageCenter->IsCurrent(scope)) break;
            if (!progress)
            {
                co_await winrt::resume_after(std::chrono::seconds(retrySeconds));
                co_await uiThread;
                retrySeconds = std::min(60, retrySeconds * 2);
                continue;
            }
            try
            {
                m_messageCenter->ApplyReadProgress(scope, batch, *progress);
                RenderMessageCenter();
                retrySeconds = 3;
            }
            catch (std::exception const& error)
            {
                if (m_logging) m_logging->Warn(error.what());
                break;
            }
            catch (winrt::hresult_error const& error)
            {
                if (m_logging) m_logging->Warn(winrt::to_string(error.message()));
                break;
            }
        }
        m_messageCenterSyncing = false;
        if (!m_exiting && m_messageCenter && !m_messageCenter->IsCurrent(scope))
            SyncMessageCenterReads();
    }

    winrt::fire_and_forget App::LoadMessageCenterImages(std::vector<MessageImage> images, std::stop_token cancellation)
    {
        const auto lifetime = get_strong();
        const winrt::apartment_context uiThread;
        for (const MessageImage& item : images)
        {
            if (m_exiting || cancellation.stop_requested() || !m_messageCenter) co_return;
            std::vector<std::uint8_t> bytes;
            co_await winrt::resume_background();
            try
            {
                const WorkerApartment apartment;
                bytes = ::Osmium::Core::DownloadImage(item.url, 16 * 1024 * 1024, false, cancellation);
            }
            catch (winrt::hresult_error const&) { bytes.clear(); }
            catch (std::exception const&) { bytes.clear(); }
            co_await uiThread;
            if (m_exiting || cancellation.stop_requested()) co_return;
            if (bytes.empty()) continue;
            try
            {
                winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
                winrt::Windows::Storage::Streams::DataWriter writer(stream.GetOutputStreamAt(0));
                writer.WriteBytes(bytes);
                co_await writer.StoreAsync();
                writer.DetachStream();
                co_await stream.FlushAsync();
                stream.Seek(0);
                winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage bitmap;
                co_await bitmap.SetSourceAsync(stream);
                if (cancellation.stop_requested()) co_return;
                item.image.Source(bitmap);
                item.image.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
                item.fallback.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
            }
            catch (winrt::hresult_error const& error)
            {
                if (m_logging) m_logging->Warn("Message image could not be decoded: " + winrt::to_string(error.message()));
            }
        }
    }

    winrt::fire_and_forget App::OpenMessageCenterMessage(std::int64_t id)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_messageCenter) co_return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        if (std::ranges::none_of(m_messageCenter->Messages(), [id](const ::Osmium::Core::CenterMessage& item) { return item.id == id; }))
        {
            RefreshMessageCenter(false);
            co_return;
        }
        const bool chinese = LocalizationService::ActiveLanguage().starts_with(L"zh");
        const winrt::apartment_context uiThread;
        std::optional<::Osmium::Core::CenterDocument> document;
        co_await winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            document = m_messageCenter->FetchDocument(scope, id, chinese);
        }
        catch (winrt::hresult_error const&) { document.reset(); }
        catch (std::exception const&) { document.reset(); }
        co_await uiThread;
        if (m_exiting || !m_messageCenter->IsCurrent(scope)) co_return;
        if (!document)
        {
            ShowErrorDialog(LocalizationService::GetString(L"MessageCenter_Failed"));
            co_return;
        }
        try
        {
            m_messageCenter->MarkRead(id);
            RenderMessageCenter();
            SyncMessageCenterReads();
            using namespace Microsoft::UI::Xaml;
            using namespace Microsoft::UI::Xaml::Controls;
            using namespace Microsoft::UI::Xaml::Documents;
            const FrameworkElement content = m_window.Content().as<FrameworkElement>();
            if (!content.XamlRoot()) co_return;
            ContentDialog dialog;
            dialog.XamlRoot(content.XamlRoot());
            dialog.RequestedTheme(content.ActualTheme());
            const auto found = std::ranges::find(m_messageCenter->Messages(), id, &::Osmium::Core::CenterMessage::id);
            dialog.Title(box_value(hstring(found == m_messageCenter->Messages().end()
                ? LocalizationService::GetString(L"MessageCenter_Title") : found->title)));
            dialog.CloseButtonText(hstring(LocalizationService::GetString(L"Dialog_Close")));
            StackPanel panel;
            panel.Spacing(10);
            CancelMessageImages imageLifetime;
            std::vector<MessageImage> images;
            if (!document->sender.empty())
            {
                TextBlock sender;
                sender.Text(hstring(LocalizationService::GetString(L"MessageCenter_ShareSender") + L": " + document->sender));
                panel.Children().Append(sender);
            }
            for (const ::Osmium::Core::CenterBlock& block : document->blocks)
            {
                const auto makeParagraph = [&block]
                {
                    TextBlock paragraph;
                    paragraph.TextWrapping(TextWrapping::Wrap);
                    paragraph.IsTextSelectionEnabled(true);
                    paragraph.Margin(Thickness{static_cast<double>(block.indent * 16 + (block.kind == L"quote" ? 12 : 0)), 0, 0, 0});
                    paragraph.FontSize(block.kind == L"heading" ? (block.level <= 2 ? 21 : 17) : 14);
                    if (block.kind == L"heading" || block.kind == L"code")
                        paragraph.FontWeight(winrt::Windows::UI::Text::FontWeight{600});
                    if (block.kind == L"quote") paragraph.FontStyle(winrt::Windows::UI::Text::FontStyle::Italic);
                    return paragraph;
                };
                TextBlock paragraph = makeParagraph();
                if (!block.marker.empty())
                {
                    Run marker;
                    marker.Text(hstring(block.marker + L"  "));
                    paragraph.Inlines().Append(marker);
                }
                for (const ::Osmium::Core::CenterRun& part : block.runs)
                {
                    if (const std::optional<winrt::Windows::Foundation::Uri> uri = MessageHttpsUri(part.image))
                    {
                        if (paragraph.Inlines().Size()) panel.Children().Append(paragraph);
                        Image image;
                        image.MaxHeight(520);
                        image.MaxWidth(640);
                        image.HorizontalAlignment(HorizontalAlignment::Left);
                        image.Visibility(Visibility::Collapsed);
                        TextBlock fallback;
                        fallback.TextWrapping(TextWrapping::Wrap);
                        fallback.Text(hstring(part.text.empty() ? LocalizationService::GetString(L"MessageCenter_ImageFailed") : part.text));
                        panel.Children().Append(image);
                        panel.Children().Append(fallback);
                        images.push_back({image, fallback, std::wstring(uri->AbsoluteUri())});
                        paragraph = makeParagraph();
                        continue;
                    }
                    Run run;
                    run.Text(hstring(part.text));
                    if (part.bold) run.FontWeight(winrt::Windows::UI::Text::FontWeight{700});
                    if (part.italic) run.FontStyle(winrt::Windows::UI::Text::FontStyle::Italic);
                    if (part.code) run.FontFamily(Microsoft::UI::Xaml::Media::FontFamily{L"Consolas"});
                    if (const std::optional<winrt::Windows::Foundation::Uri> uri = MessageHttpsUri(part.link))
                    {
                        Hyperlink link;
                        link.NavigateUri(*uri);
                        link.Inlines().Append(run);
                        paragraph.Inlines().Append(link);
                    }
                    else paragraph.Inlines().Append(run);
                }
                if (paragraph.Inlines().Size()) panel.Children().Append(paragraph);
            }
            if (!document->layoutName.empty())
            {
                const std::array args{document->layoutName};
                TextBlock description;
                description.TextWrapping(TextWrapping::Wrap);
                description.Text(hstring(LocalizationService::Format(L"MessageCenter_ShareBody", args)));
                panel.Children().Append(description);
                TextBlock guide;
                guide.TextWrapping(TextWrapping::Wrap);
                guide.Text(hstring(LocalizationService::GetString(document->accepted
                    ? L"MessageCenter_ShareAccepted" : L"MessageCenter_ShareGuide")));
                panel.Children().Append(guide);
            }
            ScrollViewer scroll;
            scroll.MaxHeight(480);
            scroll.Content(panel);
            dialog.Content(scroll);
            if (!images.empty()) LoadMessageCenterImages(std::move(images), imageLifetime.source.get_token());
            co_await dialog.ShowAsync();
        }
        catch (winrt::hresult_error const& error) { if (!m_exiting) ShowErrorDialog(error.message()); }
        catch (std::exception const& error) { if (!m_exiting) ShowErrorDialog(winrt::to_hstring(error.what())); }
    }

    winrt::fire_and_forget App::DeleteMessageCenterMessage(std::int64_t id)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_messageCenter) co_return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        if (std::ranges::none_of(m_messageCenter->Messages(), [id](const ::Osmium::Core::CenterMessage& item) { return item.id == id; }))
        {
            RefreshMessageCenter(false);
            co_return;
        }
        if (scope.userId.empty())
        {
            ShowErrorDialog(LocalizationService::GetString(L"MessageCenter_DeleteSignIn"));
            co_return;
        }
        try
        {
            using namespace Microsoft::UI::Xaml;
            using namespace Microsoft::UI::Xaml::Controls;
            const FrameworkElement content = m_window.Content().as<FrameworkElement>();
            if (!content.XamlRoot()) co_return;
            ContentDialog dialog;
            dialog.XamlRoot(content.XamlRoot());
            dialog.RequestedTheme(content.ActualTheme());
            dialog.Title(box_value(hstring(LocalizationService::GetString(L"MessageCenter_DeleteTitle"))));
            dialog.Content(box_value(hstring(LocalizationService::GetString(L"MessageCenter_DeleteBody"))));
            dialog.PrimaryButtonText(hstring(LocalizationService::GetString(L"MessageCenter_Delete")));
            dialog.CloseButtonText(hstring(LocalizationService::GetString(L"Dialog_Cancel")));
            dialog.DefaultButton(ContentDialogButton::Close);
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || !m_messageCenter->IsCurrent(scope)) co_return;
            const winrt::apartment_context uiThread;
            bool deleted = false;
            co_await winrt::resume_background();
            try
            {
                const WorkerApartment apartment;
                deleted = m_messageCenter->Delete(scope, id);
            }
            catch (winrt::hresult_error const&) { deleted = false; }
            catch (std::exception const&) { deleted = false; }
            co_await uiThread;
            if (m_exiting || !m_messageCenter->IsCurrent(scope)) co_return;
            if (deleted) RefreshMessageCenter(false);
            else ShowErrorDialog(LocalizationService::GetString(L"MessageCenter_DeleteFailed"));
        }
        catch (winrt::hresult_error const& error) { if (!m_exiting) ShowErrorDialog(error.message()); }
        catch (std::exception const& error) { if (!m_exiting) ShowErrorDialog(winrt::to_hstring(error.what())); }
    }

    void App::HandleMessageCenterAction(hstring const& action)
    {
        if (!m_messageCenter) return;
        const std::wstring_view name(action);
        if (name == L"Refresh") { RefreshMessageCenter(false); return; }
        if (name == L"More") { RefreshMessageCenter(true); return; }
        if (name == L"MarkAll")
        {
            try { m_messageCenter->MarkAllRead(); RenderMessageCenter(); SyncMessageCenterReads(); }
            catch (std::exception const& error) { ShowErrorDialog(winrt::to_hstring(error.what())); }
            catch (winrt::hresult_error const& error) { ShowErrorDialog(error.message()); }
            return;
        }
        const bool open = name.starts_with(L"Open:");
        const bool remove = name.starts_with(L"Delete:");
        if (!open && !remove) return;
        try
        {
            const std::wstring value(name.substr(open ? 5 : 7));
            std::size_t consumed{};
            const std::int64_t id = std::stoll(value, &consumed);
            if (consumed != value.size() || id == 0 || id == std::numeric_limits<std::int64_t>::min()) return;
            if (open) OpenMessageCenterMessage(id);
            else DeleteMessageCenterMessage(id);
        }
        catch (std::invalid_argument const&) {}
        catch (std::out_of_range const&) {}
    }
}
