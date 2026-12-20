module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt.Windows.Data.Json;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Osmium.ViewModels;
import Osmium.Core.AccountService;
import Osmium.Core.AccountModels;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::implementation
{
    void App::HandleTouchLayoutsAction(winrt::hstring const& action)
    {
        if (action == L"PreviewSelectedTouchLayout" || action == L"EditSelectedTouchLayout" || action == L"DeleteSelectedTouchLayout" ||
            action == L"DeletePublishedTouchLayout")
        {
            if (!m_touchLayoutsViewModel.SelectedLayouts()) return;
            if (m_window.DeferTouchLayoutsAction(action)) return;
        }
        if (action == L"LoadTouchLayoutGames") LoadTouchLayoutGames(0);
        else if (action == L"PreviousTouchLayoutGames") LoadTouchLayoutGames(-1);
        else if (action == L"NextTouchLayoutGames") LoadTouchLayoutGames(1);
        else if (action == L"ApplyTouchLayoutGame") ApplyTouchLayoutGame(false);
        else if (action == L"ClearTouchLayoutGame") ApplyTouchLayoutGame(true);
        else if (action == L"RefreshTouchLayouts") LoadTouchLayouts(true);
        else if (action == L"PreviousTouchLayouts") LoadTouchLayouts(false, false);
        else if (action == L"NextTouchLayouts") LoadTouchLayouts(false, true);
        else if (action == L"ImportSelectedTouchLayout") ImportSelectedTouchLayout();
        else if (action == L"PreviewSelectedTouchLayout") RunTouchLayoutPreview();
        else if (action == L"EditSelectedTouchLayout") RunTouchLayoutChange(false);
        else if (action == L"DeleteSelectedTouchLayout") RunTouchLayoutChange(true);
        else if (action == L"DeletePublishedTouchLayout") RunDeletePublishedTouchLayout();
    }

    using ::Osmium::Core::AccountApiResult;
    using ::Osmium::Core::LocalizationService;
    using ::Osmium::Core::OsmiumErrorCode;
    using namespace winrt::Windows::Data::Json;
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;

    std::wstring App::FormatTouchLayoutSummary(TouchLayoutSummary const& summary)
    {
        if (summary.Key.empty()) return {};
        return summary.Count ? LocalizationService::Format(summary.Key, std::span{summary.Arguments}.first(summary.Count)) :
            LocalizationService::GetString(summary.Key);
    }

    void App::SetTouchLayoutStatusKey(std::wstring_view key)
    {
        m_touchLayoutStatusKey = key;
        m_touchLayoutsViewModel.TouchLayoutStatus(key.empty() ? std::wstring{} : LocalizationService::GetString(key));
    }

    void App::SetTouchLayoutStatusText(std::wstring_view text)
    {
        m_touchLayoutStatusKey.clear();
        m_touchLayoutsViewModel.TouchLayoutStatus(hstring{text});
    }

    void App::RefreshTouchLayoutLabels()
    {
        if (!m_touchLayoutsViewModel) return;
        if (!m_touchLayoutEditErrorKey.empty())
            m_touchLayoutsViewModel.TouchLayoutEditError(LocalizationService::GetString(m_touchLayoutEditErrorKey));
        if (!m_touchLayoutGameId) m_touchLayoutsViewModel.TouchLayoutGameLabel(LocalizationService::GetString(L"Layouts_AllGames"));
        if (!m_touchLayoutGameStatusKey.empty())
            m_touchLayoutsViewModel.TouchLayoutGameStatus(LocalizationService::GetString(m_touchLayoutGameStatusKey));
        if (!m_touchLayoutStatusKey.empty())
            m_touchLayoutsViewModel.TouchLayoutStatus(LocalizationService::GetString(m_touchLayoutStatusKey));
        if (m_touchLayoutSummaries.empty()) return;
        const auto entries = m_touchLayoutsViewModel.Layouts();
        const auto selected = m_touchLayoutsViewModel.SelectedLayouts();
        const std::wstring selectedId = selected ? std::wstring(selected.Id()) : std::wstring{};
        winrt::Osmium::ViewModels::ListEntry newSelection = selected;
        for (std::uint32_t i = 0; i < entries.Size(); ++i)
        {
            const winrt::Osmium::ViewModels::ListEntry entry = entries.GetAt(i);
            const auto found = m_touchLayoutSummaries.find(std::wstring_view(entry.Id()));
            if (found == m_touchLayoutSummaries.end()) continue;
            const std::wstring summary = FormatTouchLayoutSummary(found->second);
            if (std::wstring_view(entry.Subtitle()) == summary) continue;
            const winrt::Osmium::ViewModels::ListEntry replacement{entry.Id(), entry.DisplayText()};
            replacement.Subtitle(hstring(summary));
            entries.SetAt(i, replacement);
            if (std::wstring_view(replacement.Id()) == selectedId) newSelection = replacement;
        }
        if (newSelection) m_touchLayoutsViewModel.SelectedLayouts(newSelection);
    }

    namespace
    {
        std::wstring_view TrimLayoutText(std::wstring_view text)
        {
            const std::size_t first = text.find_first_not_of(L" \t\r\n");
            if (first == std::wstring_view::npos) return {};
            return text.substr(first, text.find_last_not_of(L" \t\r\n") - first + 1);
        }
    }

    void App::PrepareTouchLayoutPreview(JsonObject const& layout)
    {
        const auto entries = m_touchLayoutsViewModel.PreviewEntries();
        entries.Clear();
        const auto value = layout.GetNamedValue(L"buttons", nullptr);
        if (!value || value.ValueType() != JsonValueType::Array) return;
        const JsonArray buttons = value.GetArray();
        constexpr double width = 360, height = 202.5;
        const auto number = [](JsonObject const& object, wchar_t const* key, double fallback)
        {
            const auto field = object.GetNamedValue(key, nullptr);
            if (!field || field.ValueType() != JsonValueType::Number) return fallback;
            const double result = field.GetNumber();
            return std::isfinite(result) ? result : fallback;
        };
        const auto text = [](JsonObject const& object, wchar_t const* key)
        {
            const auto field = object.GetNamedValue(key, nullptr);
            return field && field.ValueType() == JsonValueType::String ? std::wstring(field.GetString()) : std::wstring{};
        };
        for (std::uint32_t i = 0; i < std::min(buttons.Size(), std::uint32_t{100}); ++i)
        {
            const auto buttonValue = buttons.GetAt(i);
            if (buttonValue.ValueType() != JsonValueType::Object) continue;
            const JsonObject button = buttonValue.GetObject();
            const double diameter = std::clamp(number(button, L"size", 0.12), 0.04, 0.4) * height;
            const double radius = diameter / 2;
            const double left = std::clamp(number(button, L"x", 0.5) * width - radius, 0.0, width - diameter);
            const double top = std::clamp(number(button, L"y", 0.5) * height - radius, 0.0, height - diameter);
            const double opacity = std::clamp(number(button, L"opacity", 0.8), 0.2, 1.0);
            std::wstring label = text(button, L"label");
            if (TrimLayoutText(label).empty()) label = text(button, L"keyLabel");
            entries.Append(winrt::Osmium::ViewModels::TouchLayoutPreviewEntry{left, top, diameter, opacity, hstring{label}});
        }
    }

    void App::PrepareTouchLayoutButtonLabels(JsonObject const& layout)
    {
        m_touchLayoutsViewModel.SelectedButtonLabel(nullptr);
        const auto labels = m_touchLayoutsViewModel.ButtonLabels();
        labels.Clear();
        m_touchLayoutsViewModel.HasButtonLabels(false);
        const auto buttonsValue = layout.GetNamedValue(L"buttons", nullptr);
        if (!buttonsValue || buttonsValue.ValueType() != JsonValueType::Array) return;
        const JsonArray buttons = buttonsValue.GetArray();
        if (!buttons.Size() || buttons.Size() > 100) return;
        for (std::uint32_t i = 0; i < buttons.Size(); ++i)
        {
            const auto value = buttons.GetAt(i);
            if (value.ValueType() != JsonValueType::Object) { labels.Clear(); return; }
            const JsonObject button = value.GetObject();
            const auto read = [&button](wchar_t const* key)
            {
                const auto text = button.GetNamedValue(key, nullptr);
                return text && text.ValueType() == JsonValueType::String ? std::wstring(text.GetString()) : std::wstring{};
            };
            std::wstring label = read(L"label");
            if (TrimLayoutText(label).empty()) label = read(L"keyLabel");
            const std::wstring choice = LocalizationService::Format(L"Layouts_ButtonChoice", std::array{std::to_wstring(i + 1), label});
            const winrt::Osmium::ViewModels::ListEntry entry{hstring{std::to_wstring(i)}, hstring{choice}};
            entry.Subtitle(hstring{label});
            labels.Append(entry);
        }
        m_touchLayoutsViewModel.SelectedButtonLabel(labels.GetAt(0));
        m_touchLayoutsViewModel.HasButtonLabels(true);
    }

    bool App::ValidateTouchLayoutEdit()
    {
        m_touchLayoutEditErrorKey.clear();
        m_touchLayoutsViewModel.TouchLayoutEditError(hstring{});
        const hstring name = m_touchLayoutsViewModel.TouchLayoutName();
        if (TrimLayoutText(name).empty()) m_touchLayoutEditErrorKey = L"Layouts_NameRequired";
        else
        {
            const auto labels = m_touchLayoutsViewModel.ButtonLabels();
            for (std::uint32_t i = 0; i < labels.Size(); ++i)
            {
                const auto entry = labels.GetAt(i);
                const hstring value = entry.Subtitle();
                const std::wstring_view label = TrimLayoutText(value);
                if (label.empty() || label.size() > 32 || std::ranges::any_of(label, [](wchar_t c)
                    { return c < 0x20 || (c >= 0x7f && c <= 0x9f); }))
                {
                    m_touchLayoutsViewModel.SelectedButtonLabel(entry);
                    m_touchLayoutEditErrorKey = L"Layouts_ButtonNameInvalid";
                    break;
                }
            }
        }
        if (m_touchLayoutEditErrorKey.empty()) return true;
        m_touchLayoutsViewModel.TouchLayoutEditError(LocalizationService::GetString(m_touchLayoutEditErrorKey));
        return false;
    }

    void App::ApplyTouchLayoutGame(bool clear)
    {
        if (m_touchLayoutsViewModel.TouchLayoutModeIndex() != 2) return;
        if (clear)
        {
            m_touchLayoutGameId.reset();
            m_touchLayoutsViewModel.TouchLayoutGameLabel(LocalizationService::GetString(L"Layouts_AllGames"));
        }
        else
        {
            const winrt::Osmium::ViewModels::ListEntry game = m_touchLayoutsViewModel.SelectedGame();
            if (!game || !m_account || m_touchLayoutGamesOwner != m_account->UserId()) return;
            m_touchLayoutGameId = std::wstring(game.Id());
            m_touchLayoutsViewModel.TouchLayoutGameLabel(game.DisplayText());
        }
        m_touchLayoutsViewModel.IsGameFilterExpanded(false);
        LoadTouchLayouts(true);
    }

    winrt::fire_and_forget App::LoadTouchLayoutGames(int direction)
    {
        [[maybe_unused]] const winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || !m_account || !m_account->IsLoggedIn() || m_account->IsLocked() ||
            m_touchLayoutsViewModel.TouchLayoutModeIndex() != 2) co_return;
        if ((direction < 0 && m_touchLayoutGameHistory.empty()) || (direction > 0 && !m_touchLayoutGameNext)) co_return;

        const std::wstring owner = m_account->UserId();
        const std::uint64_t request = ++m_touchLayoutGamesRequest;
        std::optional<std::wstring> cursor = direction > 0 ? m_touchLayoutGameNext :
            direction < 0 ? m_touchLayoutGameHistory.back() : std::nullopt;
        std::wstring query = direction == 0 ? std::wstring(m_touchLayoutsViewModel.TouchLayoutGameSearch()) : m_touchLayoutGameQuery;
        const std::size_t first = query.find_first_not_of(L" \t\r\n");
        query = first == std::wstring::npos ? std::wstring{} : query.substr(first, query.find_last_not_of(L" \t\r\n") - first + 1);
        if (!m_touchLayoutGameId)
            m_touchLayoutsViewModel.TouchLayoutGameLabel(LocalizationService::GetString(L"Layouts_AllGames"));
        m_touchLayoutGamesOwner.clear();
        m_touchLayoutsViewModel.SelectedGame(nullptr);
        m_touchLayoutsViewModel.Games().Clear();
        m_touchLayoutsViewModel.CanPreviousGames(false);
        m_touchLayoutsViewModel.CanNextGames(false);
        m_touchLayoutGameStatusKey = L"Layouts_LoadingGames";
        m_touchLayoutsViewModel.TouchLayoutGameStatus(LocalizationService::GetString(m_touchLayoutGameStatusKey));

        const winrt::apartment_context ui;
        co_await winrt::resume_background();
        struct Game { std::wstring Id, Name; };
        std::vector<Game> games;
        std::optional<std::wstring> next;
        int error = OsmiumErrorCode::InvalidResponse;
        try
        {
            const auto after = cursor ? std::optional<std::wstring_view>(*cursor) : std::nullopt;
            const AccountApiResult result = m_account->GetTouchLayoutGames(after, query);
            if (!result.ok) error = result.code;
            else if (result.data && result.data.ValueType() == JsonValueType::Object)
            {
                const JsonObject data = result.data.GetObject();
                const auto items = data.GetNamedValue(L"items", nullptr);
                const auto continuation = data.GetNamedValue(L"next", nullptr);
                if (continuation && continuation.ValueType() == JsonValueType::String)
                {
                    std::wstring value(continuation.GetString());
                    if (!value.empty()) next = std::move(value);
                }
                if (items && items.ValueType() == JsonValueType::Array)
                {
                    for (const auto& value : items.GetArray())
                    {
                        if (value.ValueType() != JsonValueType::Object) continue;
                        const JsonObject item = value.GetObject();
                        const auto text = [&item](wchar_t const* key)
                        {
                            const auto value = item.GetNamedValue(key, nullptr);
                            return value && value.ValueType() == JsonValueType::String ? std::wstring(value.GetString()) : std::wstring{};
                        };
                        const std::wstring id = text(L"id");
                        std::wstring name = text(L"name");
                        if (!id.empty()) games.push_back({id, name.empty() ? id : std::move(name)});
                    }
                    error = OsmiumErrorCode::Ok;
                }
            }
        }
        catch (...) { error = OsmiumErrorCode::NetworkError; }
        co_await ui;
        if (m_exiting || !m_account || request != m_touchLayoutGamesRequest || owner != m_account->UserId() ||
            m_quickLaunchSigningOut || m_touchLayoutsViewModel.TouchLayoutModeIndex() != 2) co_return;
        m_touchLayoutGameStatusKey.clear();
        if (error != OsmiumErrorCode::Ok)
        {
            m_touchLayoutsViewModel.TouchLayoutGameStatus(AccountError(error, L""));
            co_return;
        }
        if (direction == 0) m_touchLayoutGameHistory.clear();
        else if (direction > 0) m_touchLayoutGameHistory.push_back(m_touchLayoutGameCursor);
        else m_touchLayoutGameHistory.pop_back();
        m_touchLayoutGameCursor = std::move(cursor);
        m_touchLayoutGameNext = std::move(next);
        m_touchLayoutGameQuery = std::move(query);
        m_touchLayoutGamesOwner = owner;
        const auto entries = m_touchLayoutsViewModel.Games();
        for (const Game& game : games)
        {
            const winrt::Osmium::ViewModels::ListEntry entry{hstring(game.Id), hstring(game.Name)};
            entries.Append(entry);
            if (m_touchLayoutGameId && *m_touchLayoutGameId == game.Id) m_touchLayoutsViewModel.SelectedGame(entry);
        }
        m_touchLayoutsViewModel.CanPreviousGames(!m_touchLayoutGameHistory.empty());
        m_touchLayoutsViewModel.CanNextGames(m_touchLayoutGameNext.has_value());
        if (games.empty()) m_touchLayoutGameStatusKey = L"Layouts_NoGames";
        m_touchLayoutsViewModel.TouchLayoutGameStatus(m_touchLayoutGameStatusKey.empty() ? std::wstring{} :
            LocalizationService::GetString(m_touchLayoutGameStatusKey));
    }

    winrt::fire_and_forget App::ShowTouchLayoutsDialog()
    {
        [[maybe_unused]] const winrt::com_ptr<App> lifetime = get_strong();
        try
        {
            while (!m_exiting && m_account && m_account->IsLoggedIn() && !m_account->IsLocked())
            {
                const winrt::hstring action = co_await m_window.ShowTouchLayoutsDialog();
                if (m_exiting || action.empty()) co_return;
                if (action == L"PreviewSelectedTouchLayout") co_await PreviewSelectedTouchLayout();
                else if (action == L"EditSelectedTouchLayout") co_await ChangeSelectedTouchLayout(false);
                else if (action == L"DeleteSelectedTouchLayout") co_await ChangeSelectedTouchLayout(true);
                else if (action == L"DeletePublishedTouchLayout") co_await DeleteSelectedPublishedTouchLayout();
                else co_return;
            }
        }
        catch (const winrt::hresult_error& error) { if (m_logging) m_logging->Warn(winrt::to_string(error.message())); }
        catch (const std::exception& error) { if (m_logging) m_logging->Warn(error.what()); }
    }

    winrt::fire_and_forget App::LoadTouchLayouts(bool reset, bool next, std::wstring completionKey)
    {
        auto lifetime = get_strong();
        const std::wstring gameAccount = m_account && m_account->IsLoggedIn() ? m_account->UserId() : std::wstring{};
        if (m_touchLayoutGamesAccount != gameAccount)
        {
            ++m_touchLayoutGamesRequest;
            m_touchLayoutGamesAccount = gameAccount;
            m_touchLayoutGamesOwner.clear();
            m_touchLayoutGameId.reset();
            m_touchLayoutGameCursor.reset();
            m_touchLayoutGameNext.reset();
            m_touchLayoutGameHistory.clear();
            m_touchLayoutGameQuery.clear();
            m_touchLayoutGameStatusKey.clear();
            m_touchLayoutsViewModel.SelectedGame(nullptr);
            m_touchLayoutsViewModel.Games().Clear();
            m_touchLayoutsViewModel.TouchLayoutGameSearch(hstring{});
            m_touchLayoutsViewModel.TouchLayoutGameLabel(LocalizationService::GetString(L"Layouts_AllGames"));
            m_touchLayoutsViewModel.TouchLayoutGameStatus(hstring{});
            m_touchLayoutsViewModel.CanPreviousGames(false);
            m_touchLayoutsViewModel.CanNextGames(false);
            m_touchLayoutsViewModel.IsGameFilterExpanded(false);
        }
        if (m_exiting || !m_account || !m_account->IsLoggedIn() || m_account->IsLocked() || m_quickLaunchSigningOut)
        {
            m_touchLayoutsViewModel.SetLayoutPaging(false, false);
            ++m_touchLayoutRequest;
            m_touchLayoutsViewModel.SelectedLayouts(nullptr);
            m_touchLayoutsViewModel.Layouts().Clear();
            m_touchLayoutListOwner.clear();
            m_touchLayoutSummaries.clear();
            m_ownedTouchLayoutPayloads.clear();
            m_touchLayoutRevision.reset();
            SetTouchLayoutStatusKey(L"Layouts_SignInRequired");
            co_return;
        }

        const auto owner = m_account->UserId();
        auto history = reset ? decltype(m_touchLayoutHistory){} : m_touchLayoutHistory;
        auto cursor = reset ? std::optional<std::wstring>{} : m_touchLayoutCursor;
        if (reset)
        {
            m_touchLayoutsViewModel.SetLayoutPaging(false, false);
            m_touchLayoutsViewModel.SelectedLayouts(nullptr);
            m_touchLayoutsViewModel.Layouts().Clear();
            m_ownedTouchLayoutPayloads.clear();
            m_touchLayoutRevision.reset();
            m_touchLayoutListOwner.clear();
            m_touchLayoutSummaries.clear();
        }
        else if (next)
        {
            if (!m_touchLayoutNext) co_return;
            history.push_back(cursor);
            cursor = m_touchLayoutNext;
        }
        else
        {
            if (history.empty()) co_return;
            cursor = history.back();
            history.pop_back();
        }

        const auto request = ++m_touchLayoutRequest;
        const auto mode = m_touchLayoutsViewModel.TouchLayoutModeIndex();
        const std::optional<std::wstring> gameId = mode == 2 ? m_touchLayoutGameId : std::nullopt;
        auto query = std::wstring(m_touchLayoutsViewModel.TouchLayoutSearch());
        const auto first = query.find_first_not_of(L" \t\r\n");
        query = first == std::wstring::npos ? std::wstring{} :
            query.substr(first, query.find_last_not_of(L" \t\r\n") - first + 1);
        SetTouchLayoutStatusKey(L"Layouts_Loading");

        const winrt::apartment_context ui;
        co_await winrt::resume_background();
        struct LayoutRow { std::wstring Id, Name; TouchLayoutSummary Summary; };
        std::vector<LayoutRow> rows;
        std::map<std::wstring, std::wstring, std::less<>> payloads;
        std::optional<std::wstring> nextCursor;
        std::optional<std::int64_t> revision;
        int error = OsmiumErrorCode::InvalidResponse;
        try
        {
            const auto after = cursor ? std::optional<std::wstring_view>(*cursor) : std::nullopt;
            const auto search = mode == 2 && !query.empty() ? std::optional<std::wstring_view>(query) : std::nullopt;
            const auto gameFilter = gameId ? std::optional<std::wstring_view>(*gameId) : std::nullopt;
            const auto result = mode == 0 ? m_account->GetTouchLayouts(after) :
                m_account->GetLayoutExchange(mode == 1 ? L"inbox" : mode == 2 ? L"market" : L"mine", after, search, gameFilter);
            if (!result.ok) error = result.code;
            else if (result.data && result.data.ValueType() == JsonValueType::Object)
            {
                const auto data = result.data.GetObject();
                const auto nextValue = data.GetNamedValue(mode == 0 ? L"next_cursor" : L"next", nullptr);
                if (nextValue && nextValue.ValueType() == JsonValueType::String)
                {
                    std::wstring continuation(nextValue.GetString());
                    if (!continuation.empty()) nextCursor = std::move(continuation);
                }
                if (mode == 0)
                {
                    const double value = data.GetNamedNumber(L"revision", -1);
                    if (std::isfinite(value) && value >= 0 && value < 9007199254740992.0 && value == std::trunc(value))
                        revision = static_cast<std::int64_t>(value);
                }
                const auto list = data.GetNamedValue(mode == 0 ? L"presets" : L"items", nullptr);
                if (list && list.ValueType() == JsonValueType::Array)
                {
                    for (auto const& value : list.GetArray())
                    {
                        if (value.ValueType() != JsonValueType::Object) continue;
                        const auto item = value.GetObject();
                        const auto text = [&item](wchar_t const* key)
                        {
                            const auto value = item.GetNamedValue(key, nullptr);
                            return value && value.ValueType() == JsonValueType::String ? std::wstring(value.GetString()) : std::wstring{};
                        };
                        const std::wstring id = text(L"id");
                        if (id.empty()) continue;
                        std::wstring name = text(L"name");
                        if (mode == 0)
                        {
                            const auto buttons = item.GetNamedValue(L"buttons", nullptr);
                            if (buttons && buttons.ValueType() == JsonValueType::Array)
                            {
                                JsonObject editable;
                                editable.Insert(L"id", JsonValue::CreateStringValue(id));
                                editable.Insert(L"name", JsonValue::CreateStringValue(name));
                                editable.Insert(L"buttons", buttons);
                                editable.Insert(L"builtIn", JsonValue::CreateBooleanValue(item.GetNamedBoolean(L"builtIn", false)));
                                payloads.emplace(id, std::wstring(editable.Stringify()));
                            }
                        }
                        TouchLayoutSummary summary;
                        if (mode == 2)
                        {
                            const std::wstring game = text(L"game");
                            const auto count = [&item](wchar_t const* key)
                            {
                                const auto value = item.GetNamedValue(key, nullptr);
                                const double number = value && value.ValueType() == JsonValueType::Number ? value.GetNumber() : 0;
                                return std::to_wstring(std::isfinite(number) ? static_cast<int>(std::clamp(number, 0.0, 2147483647.0)) : 0);
                            };
                            summary.Key = L"Layouts_Engagement";
                            summary.Arguments = {game, count(L"uses"), count(L"shares")};
                            summary.Count = 3;
                        }
                        else if (mode == 3)
                        {
                            const std::wstring status = text(L"status");
                            const std::wstring_view key = status == L"published" ? L"Layouts_Published" :
                                status == L"pending" ? L"Layouts_IconPending" : status == L"icon_rejected" ? L"Layouts_IconUpdateRejected" :
                                status == L"unavailable" ? L"Layouts_IconUnavailable" : L"Layouts_Rejected";
                            summary.Key = key;
                        }
                        rows.push_back({id, name.empty() ? id : std::move(name), std::move(summary)});
                    }
                    error = OsmiumErrorCode::Ok;
                }
            }
        }
        catch (...) { error = OsmiumErrorCode::NetworkError; }

        co_await ui;
        if (m_exiting || request != m_touchLayoutRequest || owner != m_account->UserId() ||
            m_quickLaunchSigningOut || mode != m_touchLayoutsViewModel.TouchLayoutModeIndex()) co_return;
        if (error != OsmiumErrorCode::Ok)
        {
            SetTouchLayoutStatusText(AccountError(error, L""));
            co_return;
        }
        m_touchLayoutsViewModel.SelectedLayouts(nullptr);
        m_touchLayoutsViewModel.Layouts().Clear();
        m_touchLayoutSummaries.clear();
        for (LayoutRow& row : rows)
        {
            const winrt::Osmium::ViewModels::ListEntry entry{hstring(row.Id), hstring(row.Name)};
            entry.Subtitle(hstring(FormatTouchLayoutSummary(row.Summary)));
            if (!row.Summary.Key.empty()) m_touchLayoutSummaries.emplace(row.Id, std::move(row.Summary));
            m_touchLayoutsViewModel.Layouts().Append(entry);
        }
        m_touchLayoutCursor = std::move(cursor);
        m_touchLayoutNext = std::move(nextCursor);
        m_touchLayoutHistory = std::move(history);
        m_touchLayoutsViewModel.SetLayoutPaging(!m_touchLayoutHistory.empty(), m_touchLayoutNext.has_value());
        m_touchLayoutRevision = revision;
        m_ownedTouchLayoutPayloads = std::move(payloads);
        m_touchLayoutListOwner = owner;
        SetTouchLayoutStatusKey(!completionKey.empty() ? std::wstring_view(completionKey) :
            rows.empty() ? L"Layouts_Empty" : L"");
    }

    winrt::fire_and_forget App::ImportSelectedTouchLayout()
    {
        auto lifetime = get_strong();
        if (m_exiting || m_touchLayoutMutationBusy || !m_account || !m_account->IsLoggedIn() ||
            m_account->IsLocked() || m_quickLaunchSigningOut || m_touchLayoutListOwner != m_account->UserId()) co_return;
        const int mode = m_touchLayoutsViewModel.TouchLayoutModeIndex();
        if (mode != 1 && mode != 2) co_return;
        const auto item = m_touchLayoutsViewModel.SelectedLayouts();
        if (!item) co_return;
        const std::wstring owner(m_touchLayoutListOwner), id(item.Id());
        m_touchLayoutMutationBusy = true;
        const winrt::apartment_context ui;
        co_await winrt::resume_background();
        AccountApiResult result;
        try { result = m_account->ImportTouchLayout(mode == 1 ? L"inbox" : L"market", id); }
        catch (...) { result.code = OsmiumErrorCode::NetworkError; }
        co_await ui;
        m_touchLayoutMutationBusy = false;
        if (m_exiting || owner != m_account->UserId() || m_quickLaunchSigningOut) co_return;
        if (!result.ok) SetTouchLayoutStatusText(AccountError(result.code, L""));
        else
        {
            LoadTouchLayouts(true, false, L"Layouts_Imported");
        }
    }

    winrt::fire_and_forget App::RunTouchLayoutPreview()
    {
        [[maybe_unused]] const winrt::com_ptr<App> lifetime = get_strong();
        try { co_await PreviewSelectedTouchLayout(); }
        catch (const winrt::hresult_error& error) { if (m_logging) m_logging->Warn(winrt::to_string(error.message())); }
        catch (const std::exception& error) { if (m_logging) m_logging->Warn(error.what()); }
    }

    winrt::Windows::Foundation::IAsyncAction App::PreviewSelectedTouchLayout()
    {
        [[maybe_unused]] const winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || m_touchLayoutPreviewBusy || !m_account || !m_account->IsLoggedIn() || m_account->IsLocked() ||
            m_quickLaunchSigningOut || m_touchLayoutListOwner != m_account->UserId()) co_return;
        const winrt::Osmium::ViewModels::ListEntry item = m_touchLayoutsViewModel.SelectedLayouts();
        if (!item) co_return;
        const int mode = m_touchLayoutsViewModel.TouchLayoutModeIndex();
        const std::wstring owner = m_touchLayoutListOwner, id(item.Id()), title(item.DisplayText());
        std::wstring payload, description;
        m_touchLayoutPreviewBusy = true;
        struct ClearBusy { bool& Busy; ~ClearBusy() { Busy = false; } } clearBusy{m_touchLayoutPreviewBusy};
        if (mode == 0)
        {
            const auto found = m_ownedTouchLayoutPayloads.find(id);
            if (found == m_ownedTouchLayoutPayloads.end()) co_return;
            payload = found->second;
        }
        else if (mode >= 1 && mode <= 3)
        {
            const winrt::apartment_context ui;
            co_await winrt::resume_background();
            int error = OsmiumErrorCode::InvalidResponse;
            try
            {
                const AccountApiResult result = m_account->GetSharedTouchLayout(mode == 1 ? L"inbox" : mode == 2 ? L"market" : L"mine", id);
                if (!result.ok) error = result.code;
                else if (result.data && result.data.ValueType() == JsonValueType::Object)
                {
                    const JsonObject data = result.data.GetObject();
                    const auto layout = data.GetNamedValue(L"layout", nullptr);
                    if (layout && layout.ValueType() == JsonValueType::Object)
                    {
                        payload = std::wstring(layout.GetObject().Stringify());
                        const auto text = [&data](wchar_t const* key)
                        {
                            const auto field = data.GetNamedValue(key, nullptr);
                            return field && field.ValueType() == JsonValueType::String ? std::wstring(field.GetString()) : std::wstring{};
                        };
                        description = text(L"game");
                        const std::wstring details = text(L"description");
                        if (!details.empty()) { if (!description.empty()) description += L"\n"; description += details; }
                        error = OsmiumErrorCode::Ok;
                    }
                }
            }
            catch (...) { error = OsmiumErrorCode::NetworkError; }
            co_await ui;
            if (m_exiting || !m_account || owner != m_account->UserId() || m_quickLaunchSigningOut ||
                mode != m_touchLayoutsViewModel.TouchLayoutModeIndex()) co_return;
            if (error != OsmiumErrorCode::Ok)
            {
                SetTouchLayoutStatusText(AccountError(error, L""));
                co_return;
            }
        }
        else co_return;

        const auto root = m_window.XamlRoot();
        if (!root) co_return;
        PrepareTouchLayoutPreview(JsonObject::Parse(payload));
        m_touchLayoutsViewModel.TouchLayoutPreviewDescription(hstring{description});
        ContentDialog dialog;
        dialog.XamlRoot(root);
        dialog.RequestedTheme(m_window.Content().as<FrameworkElement>().ActualTheme());
        dialog.Title(box_value(hstring{title}));
        dialog.CloseButtonText(hstring{LocalizationService::GetString(L"Dialog_Close")});
        dialog.DefaultButton(ContentDialogButton::Close);
        dialog.Content(m_touchLayoutsViewModel);
        dialog.ContentTemplate(Application::Current().Resources().Lookup(box_value(L"TouchLayoutPreviewDialogTemplate")).as<DataTemplate>());
        co_await dialog.ShowAsync();
    }

    winrt::fire_and_forget App::RunDeletePublishedTouchLayout()
    {
        [[maybe_unused]] const winrt::com_ptr<App> lifetime = get_strong();
        try { co_await DeleteSelectedPublishedTouchLayout(); }
        catch (const winrt::hresult_error& error) { if (m_logging) m_logging->Warn(winrt::to_string(error.message())); }
        catch (const std::exception& error) { if (m_logging) m_logging->Warn(error.what()); }
    }

    winrt::Windows::Foundation::IAsyncAction App::DeleteSelectedPublishedTouchLayout()
    {
        [[maybe_unused]] const winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || m_touchLayoutMutationBusy || !m_account || !m_account->IsLoggedIn() ||
            m_account->IsLocked() || m_quickLaunchSigningOut || m_touchLayoutsViewModel.TouchLayoutModeIndex() != 3 ||
            m_touchLayoutListOwner != m_account->UserId()) co_return;
        const winrt::Osmium::ViewModels::ListEntry item = m_touchLayoutsViewModel.SelectedLayouts();
        if (!item) co_return;
        const std::wstring owner = m_touchLayoutListOwner, id(item.Id());
        const auto root = m_window.XamlRoot();
        if (!root) co_return;
        m_touchLayoutMutationBusy = true;
        struct ClearBusy { bool& Busy; ~ClearBusy() { Busy = false; } } clearBusy{m_touchLayoutMutationBusy};
        ContentDialog dialog;
        dialog.XamlRoot(root);
        dialog.RequestedTheme(m_window.Content().as<FrameworkElement>().ActualTheme());
        dialog.Title(box_value(hstring{LocalizationService::GetString(L"Layouts_DeleteListing")}));
        dialog.Content(box_value(hstring{LocalizationService::GetString(L"Layouts_DeleteListingPrompt")}));
        dialog.ContentTemplate(Application::Current().Resources().Lookup(box_value(L"OsmiumDialogMessageTemplate")).as<DataTemplate>());
        dialog.PrimaryButtonText(hstring{LocalizationService::GetString(L"Layouts_DeleteListing")});
        dialog.CloseButtonText(hstring{LocalizationService::GetString(L"Dialog_Cancel")});
        dialog.DefaultButton(ContentDialogButton::Close);
        if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || m_exiting || !m_account ||
            m_account->IsLocked() || owner != m_account->UserId() || m_quickLaunchSigningOut) co_return;
        const winrt::apartment_context ui;
        co_await winrt::resume_background();
        AccountApiResult result;
        try { result = m_account->DeletePublishedTouchLayout(id); }
        catch (...) { result.code = OsmiumErrorCode::NetworkError; }
        co_await ui;
        if (m_exiting || owner != m_account->UserId() || m_quickLaunchSigningOut) co_return;
        if (result.ok) LoadTouchLayouts(true, false, L"Layouts_ListingDeleted");
        else SetTouchLayoutStatusText(AccountError(result.code, L""));
    }

    winrt::fire_and_forget App::RunTouchLayoutChange(bool remove)
    {
        [[maybe_unused]] const winrt::com_ptr<App> lifetime = get_strong();
        try { co_await ChangeSelectedTouchLayout(remove); }
        catch (const winrt::hresult_error& error) { if (m_logging) m_logging->Warn(winrt::to_string(error.message())); }
        catch (const std::exception& error) { if (m_logging) m_logging->Warn(error.what()); }
    }

    winrt::Windows::Foundation::IAsyncAction App::ChangeSelectedTouchLayout(bool remove)
    {
        auto lifetime = get_strong();
        if (m_exiting || m_touchLayoutMutationBusy || !m_account || !m_account->IsLoggedIn() ||
            m_account->IsLocked() || m_quickLaunchSigningOut || m_touchLayoutsViewModel.TouchLayoutModeIndex() != 0 || m_touchLayoutListOwner != m_account->UserId()) co_return;
        const auto item = m_touchLayoutsViewModel.SelectedLayouts();
        if (!item || !m_touchLayoutRevision) co_return;
        const std::wstring owner(m_touchLayoutListOwner), id(item.Id());
        const auto revision = *m_touchLayoutRevision;
        const auto found = m_ownedTouchLayoutPayloads.find(id);
        if (found == m_ownedTouchLayoutPayloads.end())
        {
            SetTouchLayoutStatusKey(L"Layouts_ReadOnly");
            co_return;
        }
        auto payload = found->second;
        if (JsonObject::Parse(payload).GetNamedBoolean(L"builtIn", false))
        {
            SetTouchLayoutStatusKey(L"Layouts_ReadOnly");
            co_return;
        }
        const winrt::apartment_context ui;
        m_touchLayoutMutationBusy = true;
        struct ClearBusy
        {
            bool& busy;
            ~ClearBusy() { busy = false; }
        } clearBusy{m_touchLayoutMutationBusy};
        try
        {
            const auto root = m_window.XamlRoot();
            if (!root) co_return;
            ContentDialog dialog;
            dialog.XamlRoot(root);
            dialog.RequestedTheme(m_window.Content().as<FrameworkElement>().ActualTheme());
            dialog.Title(box_value(hstring(LocalizationService::GetString(remove ? L"Layouts_Delete" : L"Layouts_Edit"))));
            dialog.PrimaryButtonText(LocalizationService::GetString(remove ? L"Layouts_Delete" : L"Acc_SaveBtn"));
            dialog.CloseButtonText(LocalizationService::GetString(L"Assist_CancelBtn"));
            dialog.DefaultButton(remove ? ContentDialogButton::Close : ContentDialogButton::Primary);
            if (remove)
            {
                dialog.Content(box_value(hstring(LocalizationService::GetString(L"Layouts_DeletePrompt"))));
                dialog.ContentTemplate(Application::Current().Resources().Lookup(
                    box_value(L"OsmiumDialogMessageTemplate")).as<DataTemplate>());
            }
            else
            {
                m_touchLayoutEditErrorKey.clear();
                m_touchLayoutsViewModel.TouchLayoutEditError(hstring{});
                m_touchLayoutsViewModel.TouchLayoutName(item.DisplayText());
                const JsonObject layout = JsonObject::Parse(payload);
                PrepareTouchLayoutPreview(layout);
                PrepareTouchLayoutButtonLabels(layout);
                dialog.Content(m_touchLayoutsViewModel);
                dialog.ContentTemplate(Application::Current().Resources().Lookup(
                    box_value(L"TouchLayoutEditDialogTemplate")).as<DataTemplate>());
                dialog.PrimaryButtonClick([weak = get_weak()](ContentDialog const&, ContentDialogButtonClickEventArgs const& args)
                {
                    const winrt::com_ptr<App> app = weak.get();
                    if (!app || !app->ValidateTouchLayoutEdit()) args.Cancel(true);
                });
            }
            if (co_await dialog.ShowAsync() != ContentDialogResult::Primary || m_exiting ||
                owner != m_account->UserId() || m_quickLaunchSigningOut) co_return;

            if (!remove)
            {
                auto title = std::wstring(m_touchLayoutsViewModel.TouchLayoutName());
                const auto first = title.find_first_not_of(L" \t\r\n");
                if (first == std::wstring::npos) co_return;
                title = title.substr(first, title.find_last_not_of(L" \t\r\n") - first + 1);
                JsonObject layout = JsonObject::Parse(payload);
                layout.Insert(L"name", JsonValue::CreateStringValue(title));
                const auto labels = m_touchLayoutsViewModel.ButtonLabels();
                if (labels.Size())
                {
                    const JsonArray buttons = layout.GetNamedArray(L"buttons");
                    if (buttons.Size() != labels.Size()) co_return;
                    for (std::uint32_t i = 0; i < labels.Size(); ++i)
                    {
                        const hstring value = labels.GetAt(i).Subtitle();
                        buttons.GetAt(i).GetObject().Insert(L"label", JsonValue::CreateStringValue(TrimLayoutText(value)));
                    }
                }
                payload = std::wstring(layout.Stringify());
            }

            co_await winrt::resume_background();
            AccountApiResult result;
            try
            {
                if (remove) result = m_account->ChangeTouchLayout(revision, std::nullopt, std::wstring_view(id));
                else result = m_account->ChangeTouchLayout(revision, JsonObject::Parse(payload), std::nullopt);
            }
            catch (...) { result.code = OsmiumErrorCode::NetworkError; }
            co_await ui;
            if (m_exiting || owner != m_account->UserId() || m_quickLaunchSigningOut) co_return;
            if (result.ok) LoadTouchLayouts(true);
            else if (result.httpStatusCode == 409)
                SetTouchLayoutStatusKey(L"Layouts_Conflict");
            else SetTouchLayoutStatusText(AccountError(result.code, L""));
        }
        catch (...)
        {
            if (!m_exiting) SetTouchLayoutStatusText(AccountError(OsmiumErrorCode::NetworkError, L""));
        }
    }
}
