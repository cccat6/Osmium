module;

#include "XamlWorkaround.h"
#include <wil/resource.h>
#include "UI/Xaml/Control/MessageDocumentContent.xaml.h"
#include "UI/Xaml/View/Windows/MessagePreviewWindow.xaml.h"
#include "UI/Shell/NotifyIconXamlHostWindow.xaml.h"

module Osmium.App;

import std;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Media.Imaging;
import winrt.Windows.Foundation;
import winrt.Windows.Foundation.Collections;
import winrt.Windows.Globalization.DateTimeFormatting;
import winrt.Windows.Storage.Streams;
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
        ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter MessageDateFormatter(
            ::Osmium::Core::LoggingService* logging)
        {
            using ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter;
            using ::winrt::Windows::Foundation::Collections::IIterable;
            using ::winrt::Windows::Foundation::Collections::IVector;
            try
            {
                const IVector<::winrt::hstring> languages = ::winrt::single_threaded_vector<::winrt::hstring>(
                    std::vector<::winrt::hstring>{::winrt::hstring{LocalizationService::ActiveLanguage()}});
                return DateTimeFormatter{L"shortdate shorttime", languages.as<IIterable<::winrt::hstring>>()};
            }
            catch (const ::winrt::hresult_error& error)
            {
                if (logging) logging->Warn("Could not initialize message date formatting: " + ::winrt::to_string(error.message()));
            }
            return nullptr;
        }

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

    }

    void App::SetMessageCenterStatus(MessageCenterStatus status)
    {
        m_messageCenterStatus = status;
        RefreshMessageCenterStatus();
    }

    void App::RefreshMessageCenterStatus()
    {
        if (!m_messageCenterViewModel) return;
        switch (m_messageCenterStatus)
        {
        case MessageCenterStatus::None: m_messageCenterViewModel.Status(L""); break;
        case MessageCenterStatus::Loading:
            m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_Loading"))); break;
        case MessageCenterStatus::Empty:
            m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_Empty"))); break;
        case MessageCenterStatus::Failed:
            m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_Failed"))); break;
        case MessageCenterStatus::DeleteSignIn:
            m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_DeleteSignIn"))); break;
        case MessageCenterStatus::DeleteFailed:
            m_messageCenterViewModel.Status(hstring(LocalizationService::GetString(L"MessageCenter_DeleteFailed"))); break;
        }
    }

    void App::RenderMessageCenter()
    {
        if (!m_messageCenter) { CloseMessagePreviews(); return; }
        std::vector<std::int64_t> stalePreviews;
        for (const auto& [id, preview] : m_messagePreviews)
            if (!m_messageCenter->IsCurrent(preview.scope) || m_messageCenter->Removed(id)) stalePreviews.push_back(id);
        for (const std::int64_t id : stalePreviews) CloseMessagePreview(id);
        if (!m_messageCenterViewModel) return;
        const std::span<const ::Osmium::Core::CenterMessage> messages = m_messageCenter->Messages();
        const auto entries = m_messageCenterViewModel.Messages();
        const ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter formatter =
            MessageDateFormatter(m_logging.get());
        const std::wstring unreadFormat = LocalizationService::GetString(L"MessageCenter_UnreadTitleFmt");
        std::uint32_t index{};
        for (const ::Osmium::Core::CenterMessage& message : messages)
        {
            const hstring id{std::to_wstring(message.id)};
            const std::wstring titleText = message.LocalizedTitle();
            const hstring title{titleText};
            const hstring preview{message.LocalizedPreview()};
            const hstring published{MessagePublishedText(message.publishedAt, formatter)};
            const bool unread = m_messageCenter->IsUnread(message.id);
            const hstring accessibleTitle{unread ? LocalizationService::FormatText(unreadFormat, std::array{titleText}) : titleText};
            if (index < entries.Size())
            {
                const ::winrt::Osmium::ViewModels::MessageCenterEntry current = entries.GetAt(index);
                if (current.Id() != id || current.Title() != title || current.Preview() != preview ||
                    current.PublishedText() != published)
                    entries.SetAt(index, ::winrt::Osmium::ViewModels::MessageCenterEntry{id, title, preview, published, accessibleTitle, unread});
                else current.SetUnread(unread, accessibleTitle);
            }
            else entries.Append(::winrt::Osmium::ViewModels::MessageCenterEntry{id, title, preview, published, accessibleTitle, unread});
            ++index;
        }
        while (entries.Size() > index) entries.RemoveAtEnd();
        m_messageCenterViewModel.HasMore(!m_messageCenter->Cursor().empty());
        m_messageCenterViewModel.CanMarkAllRead(m_messageCenter->HasUnread());
        m_messageCenterViewModel.HasNew(m_messageCenter->HasNew());
    }

    void App::HandleMessageCenterChanged(::winrt::Windows::Data::Json::JsonObject const& message)
    {
        if (m_exiting || !m_messageCenter || !m_account) return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        ::Osmium::Core::CenterInboxChange change = ::Osmium::Core::CenterInboxChange::Refresh;
        try { change = m_messageCenter->ApplyInboxChange(scope, message); }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not apply message notification: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        if (change == ::Osmium::Core::CenterInboxChange::Ignored) return;
        if (change == ::Osmium::Core::CenterInboxChange::ReadProgress)
        {
            RenderMessageCenter();
            SyncMessageCenterReads();
            return;
        }
        if (change == ::Osmium::Core::CenterInboxChange::Deleted) RenderMessageCenter();
        RefreshMessageCenter(false, m_window && m_window.SelectedSection() == L"MessageCenter");
    }

    winrt::fire_and_forget App::RefreshMessageCenter(bool append, bool acknowledge)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_messageCenter) co_return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        const std::wstring cursor = append ? m_messageCenter->Cursor() : std::wstring{};
        if (append && (scope != m_messageCenterScope || cursor.empty() || m_messageCenterViewModel.IsLoading())) co_return;
        if (!append && m_messageCenterViewModel.IsLoading() && scope == m_messageCenterScope)
        {
            if (acknowledge) m_messageCenterQueuedRefresh = MessageRefreshRequest::Acknowledge;
            else if (m_messageCenterQueuedRefresh == MessageRefreshRequest::None)
                m_messageCenterQueuedRefresh = MessageRefreshRequest::Background;
            co_return;
        }
        if (scope != m_messageCenterScope)
        {
            m_messageCenterQueuedRefresh = MessageRefreshRequest::None;
            SetMessageCenterStatus(MessageCenterStatus::None);
        }
        m_messageCenterScope = scope;
        m_nextMessageCenterRefresh = std::chrono::steady_clock::now() + std::chrono::minutes(5);
        const std::uint64_t request = ++m_messageCenterRequest;
        m_messageCenterViewModel.IsLoading(true);
        const bool chinese = LocalizationService::ActiveLanguage().starts_with(L"zh");
        if (acknowledge && !append) SetMessageCenterStatus(MessageCenterStatus::Loading);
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
        try { co_await uiThread; }
        catch (const winrt::hresult_error& error)
        {
            OutputDebugStringW((L"Could not resume message refresh on the UI thread: " + std::wstring(error.message()) + L"\r\n").c_str());
            co_return;
        }
        if (request != m_messageCenterRequest) co_return;
        m_messageCenterViewModel.IsLoading(false);
        const MessageRefreshRequest queued = std::exchange(m_messageCenterQueuedRefresh, MessageRefreshRequest::None);
        if (m_exiting || !m_messageCenter->IsCurrent(scope)) co_return;
        try
        {
            if (!page)
            {
                if (acknowledge) SetMessageCenterStatus(MessageCenterStatus::Failed);
            }
            else
            {
                m_messageCenter->ApplyPage(scope, std::move(*page), append, acknowledge);
                if (!append)
                {
                    const std::optional<::Osmium::Core::CenterMessage> notification = m_messageCenter->TakeNotification();
                    if (notification && m_trayIcon)
                        winrt::get_self<winrt::Osmium::UI::Shell::implementation::NotifyIconXamlHostWindow>(m_trayIcon)
                            ->ShowNotification(hstring{notification->LocalizedTitle()}, hstring{notification->LocalizedPreview()});
                }
                RenderMessageCenter();
                try { RefreshMessagePreviews(); }
                catch (const ::winrt::hresult_error& error)
                {
                    if (m_logging) m_logging->Warn("Could not refresh message previews: " + ::winrt::to_string(error.message()));
                }
                catch (const std::exception& error)
                {
                    if (m_logging) m_logging->Warn(error.what());
                }
                SetMessageCenterStatus(m_messageCenter->Messages().empty() ? MessageCenterStatus::Empty : MessageCenterStatus::None);
                SyncMessageCenterReads();
            }
        }
        catch (std::exception const& error)
        {
            SetMessageCenterStatus(MessageCenterStatus::Failed);
            if (m_logging) m_logging->Warn(error.what());
        }
        catch (winrt::hresult_error const& error)
        {
            SetMessageCenterStatus(MessageCenterStatus::Failed);
            if (m_logging) m_logging->Warn(::winrt::to_string(error.message()));
        }
        if (queued != MessageRefreshRequest::None)
            RefreshMessageCenter(false, queued == MessageRefreshRequest::Acknowledge);
    }

    winrt::fire_and_forget App::SyncMessageCenterReads()
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_messageCenter || m_messageCenterSyncing) co_return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        if (scope != m_messageCenterReadScope)
        {
            m_messageCenterReadScope = scope;
            m_messageCenterReadRetryAt = {};
            m_messageCenterReadRetrySeconds = 3;
        }
        if (scope.userId.empty()) { m_messageCenterReadRetryAt = {}; co_return; }
        if (m_messageCenterReadRetryAt != std::chrono::steady_clock::time_point{} &&
            std::chrono::steady_clock::now() < m_messageCenterReadRetryAt) co_return;
        m_messageCenterReadRetryAt = {};
        m_messageCenterSyncing = true;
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
            try { co_await uiThread; }
            catch (const winrt::hresult_error& error)
            {
                OutputDebugStringW((L"Could not resume message read sync on the UI thread: " + std::wstring(error.message()) + L"\r\n").c_str());
                co_return;
            }
            if (m_exiting || !m_messageCenter->IsCurrent(scope)) break;
            if (!progress)
            {
                m_messageCenterReadRetryAt = std::chrono::steady_clock::now() + std::chrono::seconds(m_messageCenterReadRetrySeconds);
                m_messageCenterReadRetrySeconds = std::min(60, m_messageCenterReadRetrySeconds * 2);
                break;
            }
            try
            {
                m_messageCenter->ApplyReadProgress(scope, batch, *progress);
                RenderMessageCenter();
                m_messageCenterReadRetrySeconds = 3;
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

    void App::QueueMessageCenterImages(std::vector<MessageImage> images, std::stop_token cancellation)
    {
        if (m_exiting || cancellation.stop_requested()) return;
        for (MessageImage& image : images)
            m_messageImageQueue.push_back({std::move(image), cancellation});
        PumpMessageCenterImages();
    }

    void App::DiscardQueuedMessageImages(std::stop_token cancellation)
    {
        std::erase_if(m_messageImageQueue, [cancellation](const MessageImageRequest& request)
        {
            return request.m_cancellation == cancellation;
        });
    }

    void App::PumpMessageCenterImages()
    {
        constexpr std::size_t maxConcurrentImages = 3;
        if (m_exiting)
        {
            m_messageImageQueue.clear();
            return;
        }
        while (m_messageImagesLoading < maxConcurrentImages && !m_messageImageQueue.empty())
        {
            MessageImageRequest request = std::move(m_messageImageQueue.front());
            m_messageImageQueue.pop_front();
            if (request.m_cancellation.stop_requested()) continue;
            ++m_messageImagesLoading;
            try { LoadMessageCenterImage(std::move(request)); }
            catch (const std::exception& error)
            {
                --m_messageImagesLoading;
                OutputDebugStringA(error.what());
            }
        }
    }

    winrt::fire_and_forget App::LoadMessageCenterImage(MessageImageRequest request)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        const ::winrt::apartment_context uiThread;
        std::vector<std::uint8_t> bytes;
        try
        {
            co_await ::winrt::resume_background();
            const WorkerApartment apartment;
            bytes = ::Osmium::Core::DownloadImage(request.m_image.m_url, 16 * 1024 * 1024, false, request.m_cancellation);
        }
        catch (const ::winrt::hresult_error&) {}
        catch (const std::exception&) {}
        catch (...) { OutputDebugStringW(L"Could not download message image.\r\n"); }

        try { co_await uiThread; }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW((L"Could not resume message image on the UI thread: " + std::wstring(error.message()) + L"\r\n").c_str());
            co_return;
        }

        if (!m_exiting && !request.m_cancellation.stop_requested())
        {
            bool failed = bytes.empty();
            if (!failed)
            {
                try
                {
                    ::winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
                    ::winrt::Windows::Storage::Streams::DataWriter writer(stream.GetOutputStreamAt(0));
                    writer.WriteBytes(bytes);
                    co_await writer.StoreAsync();
                    writer.DetachStream();
                    co_await stream.FlushAsync();
                    stream.Seek(0);
                    ::winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage bitmap;
                    bitmap.DecodePixelWidth(1280);
                    co_await bitmap.SetSourceAsync(stream);
                    if (!m_exiting && !request.m_cancellation.stop_requested()) request.m_image.m_preview.SetImage(bitmap);
                }
                catch (const ::winrt::hresult_error& error)
                {
                    failed = true;
                    if (m_logging) m_logging->Warn("Message image could not be decoded: " + ::winrt::to_string(error.message()));
                }
                catch (const std::exception& error)
                {
                    failed = true;
                    if (m_logging) m_logging->Warn(error.what());
                }
                catch (...)
                {
                    failed = true;
                    OutputDebugStringW(L"Could not decode message image.\r\n");
                }
            }
            if (failed && !m_exiting && !request.m_cancellation.stop_requested())
            {
                try { request.m_image.m_preview.ShowFailure(); }
                catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
            }
        }
        --m_messageImagesLoading;
        PumpMessageCenterImages();
    }

    void App::CloseMessagePreview(std::int64_t id)
    {
        const auto found = m_messagePreviews.find(id);
        if (found == m_messagePreviews.end()) return;
        const auto window = found->second.window;
        found->second.cancellation.request_stop();
        DiscardQueuedMessageImages(found->second.cancellation.get_token());
        m_messagePreviews.erase(found);
        try { if (window) window.Close(); }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not close message preview: " + ::winrt::to_string(error.message()));
        }
    }

    void App::CloseMessagePreviews()
    {
        while (!m_messagePreviews.empty()) CloseMessagePreview(m_messagePreviews.begin()->first);
    }

    void App::RefreshMessagePreviews()
    {
        if (!m_messageCenter) { CloseMessagePreviews(); return; }
        const ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter formatter =
            MessageDateFormatter(m_logging.get());
        std::vector<std::int64_t> stale;
        for (auto& [id, preview] : m_messagePreviews)
        {
            if (!m_messageCenter->IsCurrent(preview.scope)) { stale.push_back(id); continue; }
            const ::winrt::Osmium::UI::Xaml::View::Windows::implementation::MessagePreviewWindow* const window =
                ::winrt::get_self<::winrt::Osmium::UI::Xaml::View::Windows::implementation::MessagePreviewWindow>(preview.window);
            const std::span<const ::Osmium::Core::CenterMessage> messages = m_messageCenter->Messages();
            const auto message = std::ranges::find(messages, id, &::Osmium::Core::CenterMessage::id);
            // A preview can outlive the page containing its message.
            if (message != messages.end() && preview.message != *message) preview.message = *message;
            window->SetPublishedText(hstring{MessagePublishedText(preview.message.publishedAt, formatter)});
            preview.window.RefreshLocalizedLabels();
            const bool rejected = preview.message.kind == ::Osmium::Core::CenterMessageKind::LayoutIconRejected ||
                preview.message.kind == ::Osmium::Core::CenterMessageKind::AvatarRejected;
            window->SetMessageText(hstring{preview.message.LocalizedTitle()}, hstring{preview.message.LocalizedPreview()}, rejected);
        }
        for (const std::int64_t id : stale) CloseMessagePreview(id);
    }

    void App::RefreshMessagePreviewLanguages()
    {
        if (m_exiting || !m_messageCenter) return;
        const bool chinese = LocalizationService::ActiveLanguage().starts_with(L"zh");
        for (auto& [id, preview] : m_messagePreviews)
        {
            if (!m_messageCenter->IsCurrent(preview.scope)) continue;
            const std::stop_token previous = preview.cancellation.get_token();
            preview.cancellation.request_stop();
            DiscardQueuedMessageImages(previous);
            preview.cancellation = std::stop_source{};
            LoadMessagePreview(id, preview.scope, preview.cancellation.get_token(), chinese);
        }
    }

    winrt::fire_and_forget App::LoadMessagePreview(std::int64_t id, ::Osmium::Core::MessageCenterScope scope,
        std::stop_token cancellation, bool chinese)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        const ::winrt::apartment_context uiThread;
        std::optional<::Osmium::Core::CenterDocument> document;
        co_await ::winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            if (!cancellation.stop_requested()) document = m_messageCenter->FetchDocument(scope, id, chinese);
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not reload message: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        try { co_await uiThread; }
        catch (const ::winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
            co_return;
        }

        const auto found = m_messagePreviews.find(id);
        if (m_exiting || cancellation.stop_requested() || found == m_messagePreviews.end() ||
            found->second.cancellation.get_token() != cancellation || !m_messageCenter->IsCurrent(scope)) co_return;
        const ::winrt::Osmium::UI::Xaml::View::Windows::MessagePreviewWindow window = found->second.window;
        try
        {
            if (m_messageCenter->Removed(id))
            {
                CloseMessagePreview(id);
                co_return;
            }
            if (document)
            {
                m_messageCenter->MarkRead(id);
                RenderMessageCenter();
                SyncMessageCenterReads();
            }

            // Rendering can close previews whose messages were removed.
            const auto current = m_messagePreviews.find(id);
            if (current == m_messagePreviews.end() || cancellation.stop_requested() ||
                current->second.cancellation.get_token() != cancellation) co_return;
            const ::winrt::Osmium::UI::Xaml::View::Windows::implementation::MessagePreviewWindow* const implementation =
                ::winrt::get_self<::winrt::Osmium::UI::Xaml::View::Windows::implementation::MessagePreviewWindow>(window);
            if (!document)
            {
                implementation->ShowFailure();
                co_return;
            }
            std::vector<MessageImage> images = implementation->SetDocument(
                *document, hstring{current->second.message.LocalizedPreview()}, cancellation);
            if (!images.empty()) QueueMessageCenterImages(std::move(images), cancellation);
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not render reloaded message: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        if (!cancellation.stop_requested())
        {
            try { window.ShowFailure(); }
            catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        }
    }

    void App::OpenMessageCenterMessage(std::int64_t id)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || !m_messageCenter || !m_window) return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        if (const auto existing = m_messagePreviews.find(id); existing != m_messagePreviews.end())
        {
            if (existing->second.scope == scope) { existing->second.window.Activate(); return; }
            CloseMessagePreview(id);
        }
        ::Osmium::Core::CenterMessage message;
        {
            const auto messages = m_messageCenter->Messages();
            const auto found = std::ranges::find(messages, id, &::Osmium::Core::CenterMessage::id);
            if (found == messages.end()) { RefreshMessageCenter(false); return; }
            message = *found;
        }
        try
        {
            const auto root = m_window.Content().as<::winrt::Microsoft::UI::Xaml::FrameworkElement>();
            ::winrt::Osmium::UI::Xaml::View::Windows::MessagePreviewWindow window{};
            const ::winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter formatter =
                MessageDateFormatter(m_logging.get());
            const std::wstring title = message.LocalizedTitle();
            const std::int64_t publishedAt = message.publishedAt;
            const auto inserted = m_messagePreviews.emplace(id, MessagePreview{window, scope, std::stop_source{}, std::move(message)});
            const std::stop_token cancellation = inserted.first->second.cancellation.get_token();
            window.Configure(hstring{title}, hstring{MessagePublishedText(publishedAt, formatter)}, root.ActualTheme());
            ApplyThemeToWindow(window);
            window.Closed([weak = get_weak(), id](const auto& sender, const auto&)
            {
                if (const auto app = weak.get())
                {
                    const auto found = app->m_messagePreviews.find(id);
                    if (found == app->m_messagePreviews.end()) return;
                    const auto closed = sender.template try_as<::winrt::Osmium::UI::Xaml::View::Windows::MessagePreviewWindow>();
                    if (closed && found->second.window == closed)
                    {
                        found->second.cancellation.request_stop();
                        app->DiscardQueuedMessageImages(found->second.cancellation.get_token());
                        app->m_messagePreviews.erase(found);
                    }
                }
            });
            window.Activate();
            const bool chinese = LocalizationService::ActiveLanguage().starts_with(L"zh");
            LoadMessagePreview(id, scope, cancellation, chinese);
        }
        catch (const ::winrt::hresult_error& error)
        {
            CloseMessagePreview(id);
            if (!m_exiting) ShowErrorDialog(error.message());
        }
        catch (const std::exception& error)
        {
            CloseMessagePreview(id);
            if (!m_exiting) ShowErrorDialog(::winrt::to_hstring(error.what()));
        }
    }

    winrt::fire_and_forget App::DeleteMessageCenterMessage(std::int64_t id)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_messageCenter || m_messageCenterDeleteDialogOpen) co_return;
        const ::Osmium::Core::MessageCenterScope scope = m_messageCenter->BeginScope();
        if (std::ranges::none_of(m_messageCenter->Messages(), [id](const ::Osmium::Core::CenterMessage& item) { return item.id == id; }))
        {
            RefreshMessageCenter(false);
            co_return;
        }
        if (scope.userId.empty())
        {
            SetMessageCenterStatus(MessageCenterStatus::DeleteSignIn);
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
            ContentDialogResult result;
            {
                m_messageCenterDeleteDialogOpen = true;
                const auto resetDialog = wil::scope_exit([this] { m_messageCenterDeleteDialogOpen = false; });
                result = co_await dialog.ShowAsync();
            }
            if (result != ContentDialogResult::Primary || !m_messageCenter->IsCurrent(scope) ||
                std::ranges::none_of(m_messageCenter->Messages(), [id](const ::Osmium::Core::CenterMessage& item) { return item.id == id; })) co_return;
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
            try { co_await uiThread; }
            catch (const winrt::hresult_error& error)
            {
                OutputDebugStringW((L"Could not resume message deletion on the UI thread: " + std::wstring(error.message()) + L"\r\n").c_str());
                co_return;
            }
            if (m_exiting || !m_messageCenter->IsCurrent(scope)) co_return;
            if (deleted)
            {
                CloseMessagePreview(id);
                try { m_messageCenter->Forget(scope, id); }
                catch (const std::exception& error)
                {
                    if (m_logging) m_logging->Warn("Could not persist the removed message state: " + std::string(error.what()));
                }
                RenderMessageCenter();
                RefreshMessageCenter(false);
            }
            else SetMessageCenterStatus(MessageCenterStatus::DeleteFailed);
        }
        catch (winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn("Could not delete message: " + ::winrt::to_string(error.message()));
            if (!m_exiting && m_messageCenter->IsCurrent(scope)) SetMessageCenterStatus(MessageCenterStatus::DeleteFailed);
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(error.what());
            if (!m_exiting && m_messageCenter->IsCurrent(scope)) SetMessageCenterStatus(MessageCenterStatus::DeleteFailed);
        }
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
