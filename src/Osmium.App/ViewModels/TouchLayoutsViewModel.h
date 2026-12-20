#pragma once

import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.Foundation.Collections;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Microsoft.UI.Xaml.Controls;
#include "ViewModels/TouchLayoutsViewModel.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct TouchLayoutsViewModel : TouchLayoutsViewModelT<TouchLayoutsViewModel>
    {
        using Entry = winrt::Osmium::ViewModels::ListEntry;
        using Entries = Windows::Foundation::Collections::IObservableVector<Entry>;
        using Strings = Windows::Foundation::Collections::IObservableVector<hstring>;

        TouchLayoutsViewModel() = default;
        int32_t TouchLayoutModeIndex() const { return m_touchLayoutModeIndex; }
        void TouchLayoutModeIndex(int32_t value);
        Microsoft::UI::Xaml::Visibility OwnedActionsVisibility() const noexcept
        {
            return m_touchLayoutModeIndex == 0 ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        Microsoft::UI::Xaml::Visibility SharedActionsVisibility() const noexcept
        {
            return m_touchLayoutModeIndex == 1 || m_touchLayoutModeIndex == 2
                ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        Microsoft::UI::Xaml::Visibility ListingActionsVisibility() const noexcept
        {
            return m_touchLayoutModeIndex == 3 ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        Microsoft::UI::Xaml::Visibility MarketFilterVisibility() const noexcept
        {
            return m_touchLayoutModeIndex == 2 ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        bool IsGameFilterExpanded() const noexcept { return m_gameFilterExpanded; }
        void IsGameFilterExpanded(bool value);
        hstring TouchLayoutGameSearch() const { return m_gameSearch; }
        void TouchLayoutGameSearch(hstring const& value);
        hstring TouchLayoutGameLabel() const { return m_gameLabel; }
        void TouchLayoutGameLabel(hstring const& value);
        hstring TouchLayoutGameStatus() const { return m_gameStatus; }
        void TouchLayoutGameStatus(hstring const& value);
        Entries Games() const { return m_games; }
        Entry SelectedGame() const { return m_selectedGame; }
        void SelectedGame(Entry const& value);
        bool CanPreviousLayouts() const noexcept { return m_canPreviousLayouts; }
        bool CanNextLayouts() const noexcept { return m_canNextLayouts; }
        ::winrt::Microsoft::UI::Xaml::Visibility LayoutPagingVisibility() const noexcept
        {
            return m_canPreviousLayouts || m_canNextLayouts ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible :
                ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        void SetLayoutPaging(bool previous, bool next);
        void RequestSearchOnEnter(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args);
        void RequestPreview(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::Controls::ItemClickEventArgs const& args);
        bool CanPreviousGames() const noexcept { return m_canPreviousGames; }
        void CanPreviousGames(bool value);
        bool CanNextGames() const noexcept { return m_canNextGames; }
        void CanNextGames(bool value);
        hstring TouchLayoutSearch() const { return m_touchLayoutSearch; }
        void TouchLayoutSearch(hstring const& value);
        hstring TouchLayoutStatus() const { return m_touchLayoutStatus; }
        void TouchLayoutStatus(hstring const& value);
        hstring TouchLayoutName() const { return m_touchLayoutName; }
        void TouchLayoutName(hstring const& value);
        hstring TouchLayoutEditError() const { return m_editError; }
        void TouchLayoutEditError(hstring const& value);
        Microsoft::UI::Xaml::Visibility TouchLayoutEditErrorVisibility() const noexcept
        {
            return m_editError.empty() ? Microsoft::UI::Xaml::Visibility::Collapsed : Microsoft::UI::Xaml::Visibility::Visible;
        }
        Microsoft::UI::Xaml::Visibility ButtonLabelsVisibility() const noexcept
        {
            return m_hasButtonLabels ? Microsoft::UI::Xaml::Visibility::Visible : Microsoft::UI::Xaml::Visibility::Collapsed;
        }
        bool HasButtonLabels() const noexcept { return m_hasButtonLabels; }
        void HasButtonLabels(bool value);
        Windows::Foundation::Collections::IObservableVector<winrt::Osmium::ViewModels::TouchLayoutPreviewEntry> PreviewEntries() const { return m_previewEntries; }
        hstring TouchLayoutPreviewDescription() const { return m_previewDescription; }
        void TouchLayoutPreviewDescription(hstring const& value);
        Microsoft::UI::Xaml::Visibility TouchLayoutPreviewDescriptionVisibility() const noexcept
        {
            return m_previewDescription.empty() ? Microsoft::UI::Xaml::Visibility::Collapsed : Microsoft::UI::Xaml::Visibility::Visible;
        }
        Entries ButtonLabels() const { return m_buttonLabels; }
        Entry SelectedButtonLabel() const { return m_selectedButtonLabel; }
        void SelectedButtonLabel(Entry const& value);
        hstring TouchLayoutButtonName() const { return m_selectedButtonLabel ? m_selectedButtonLabel.Subtitle() : hstring{}; }
        void TouchLayoutButtonName(hstring const& value);
        Entries Layouts() const { return m_layouts; }
        Entry SelectedLayouts() const { return m_selectedLayouts; }
        void SelectedLayouts(Entry const& value);
        void RequestAction(Windows::Foundation::IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const& args)
        {
            m_actions.RequestAction(sender, args);
        }
        event_token ActionRequested(Windows::Foundation::EventHandler<Windows::Foundation::IInspectable> const& handler)
        {
            return m_actions.ActionRequested(handler);
        }
        void ActionRequested(event_token const& token) noexcept { m_actions.ActionRequested(token); }
        event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler) { return m_propertyChanged.add(handler); }
        void PropertyChanged(event_token const& token) noexcept { m_propertyChanged.remove(token); }

    private:
        int32_t m_touchLayoutModeIndex{};
        hstring m_touchLayoutSearch{}, m_touchLayoutName{};
        hstring m_touchLayoutStatus{};
        winrt::Osmium::ViewModels::PageActionViewModel m_actions;
        hstring m_gameSearch, m_gameLabel, m_gameStatus;
        bool m_gameFilterExpanded{}, m_canPreviousGames{}, m_canNextGames{};
        bool m_canPreviousLayouts{}, m_canNextLayouts{};
        hstring m_editError, m_previewDescription;
        bool m_hasButtonLabels{};
        Windows::Foundation::Collections::IObservableVector<winrt::Osmium::ViewModels::TouchLayoutPreviewEntry> m_previewEntries{
            single_threaded_observable_vector<winrt::Osmium::ViewModels::TouchLayoutPreviewEntry>()};
        Entries m_buttonLabels{single_threaded_observable_vector<Entry>()};
        Entry m_selectedButtonLabel{nullptr};
        Entries m_games{single_threaded_observable_vector<Entry>()};
        Entry m_selectedGame{nullptr};
        Entries m_layouts{single_threaded_observable_vector<Entry>()};
        Entry m_selectedLayouts{nullptr};
        event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct TouchLayoutsViewModel : TouchLayoutsViewModelT<TouchLayoutsViewModel, implementation::TouchLayoutsViewModel> {};
}
