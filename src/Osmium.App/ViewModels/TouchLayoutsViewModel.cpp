#include "XamlWorkaround.h"
#include "ViewModels/TouchLayoutsViewModel.h"
import winrt.Windows.System;
#if __has_include("ViewModels/TouchLayoutsViewModel.g.cpp")
#include "ViewModels/TouchLayoutsViewModel.g.cpp"
#endif

namespace winrt::Osmium::ViewModels::implementation
{
    void TouchLayoutsViewModel::TouchLayoutModeIndex(int32_t value)
    {
        if (m_touchLayoutModeIndex == value) return;
        m_touchLayoutModeIndex = value;
        if (value != 2) IsGameFilterExpanded(false);
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutModeIndex"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"OwnedActionsVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SharedActionsVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ListingActionsVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"MarketFilterVisibility"});
    }

    void TouchLayoutsViewModel::SetLayoutPaging(bool previous, bool next)
    {
        if (m_canPreviousLayouts == previous && m_canNextLayouts == next) return;
        m_canPreviousLayouts = previous;
        m_canNextLayouts = next;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanPreviousLayouts"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanNextLayouts"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"LayoutPagingVisibility"});
    }

    void TouchLayoutsViewModel::RequestSearchOnEnter(::winrt::Windows::Foundation::IInspectable const& sender,
        ::winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args)
    {
        if (args.Key() != ::winrt::Windows::System::VirtualKey::Enter) return;
        const auto box = sender.try_as<::winrt::Microsoft::UI::Xaml::Controls::TextBox>();
        if (box) m_actions.RequestNamedAction(unbox_value_or<hstring>(box.Tag(), L""));
    }

    void TouchLayoutsViewModel::RequestPreview(::winrt::Windows::Foundation::IInspectable const&,
        ::winrt::Microsoft::UI::Xaml::Controls::ItemClickEventArgs const& args)
    {
        const Entry entry = args.ClickedItem().try_as<Entry>();
        if (!entry) return;
        SelectedLayouts(entry);
        m_actions.RequestNamedAction(L"PreviewSelectedTouchLayout");
    }

    void TouchLayoutsViewModel::IsGameFilterExpanded(bool value)
    {
        if (m_gameFilterExpanded == value) return;
        m_gameFilterExpanded = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"IsGameFilterExpanded"});
        if (value) m_actions.RequestNamedAction(L"LoadTouchLayoutGames");
    }

    void TouchLayoutsViewModel::TouchLayoutGameSearch(hstring const& value)
    {
        if (m_gameSearch == value) return;
        m_gameSearch = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutGameSearch"});
    }

    void TouchLayoutsViewModel::TouchLayoutGameLabel(hstring const& value)
    {
        if (m_gameLabel == value) return;
        m_gameLabel = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutGameLabel"});
    }

    void TouchLayoutsViewModel::TouchLayoutGameStatus(hstring const& value)
    {
        if (m_gameStatus == value) return;
        m_gameStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutGameStatus"});
    }

    void TouchLayoutsViewModel::SelectedGame(Entry const& value)
    {
        if (m_selectedGame == value) return;
        m_selectedGame = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SelectedGame"});
    }

    void TouchLayoutsViewModel::CanPreviousGames(bool value)
    {
        if (m_canPreviousGames == value) return;
        m_canPreviousGames = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanPreviousGames"});
    }

    void TouchLayoutsViewModel::CanNextGames(bool value)
    {
        if (m_canNextGames == value) return;
        m_canNextGames = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanNextGames"});
    }

    void TouchLayoutsViewModel::TouchLayoutSearch(hstring const& value)
    {
        if (m_touchLayoutSearch == value) return;
        m_touchLayoutSearch = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutSearch"});
    }

    void TouchLayoutsViewModel::TouchLayoutStatus(hstring const& value)
    {
        if (m_touchLayoutStatus == value) return;
        m_touchLayoutStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutStatus"});
    }

    void TouchLayoutsViewModel::TouchLayoutName(hstring const& value)
    {
        if (m_touchLayoutName == value) return;
        m_touchLayoutName = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutName"});
    }

    void TouchLayoutsViewModel::TouchLayoutPreviewDescription(hstring const& value)
    {
        if (m_previewDescription == value) return;
        m_previewDescription = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutPreviewDescription"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutPreviewDescriptionVisibility"});
    }

    void TouchLayoutsViewModel::TouchLayoutEditError(hstring const& value)
    {
        if (m_editError == value) return;
        m_editError = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutEditError"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutEditErrorVisibility"});
    }

    void TouchLayoutsViewModel::HasButtonLabels(bool value)
    {
        if (m_hasButtonLabels == value) return;
        m_hasButtonLabels = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HasButtonLabels"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ButtonLabelsVisibility"});
    }

    void TouchLayoutsViewModel::SelectedButtonLabel(Entry const& value)
    {
        if (m_selectedButtonLabel == value) return;
        m_selectedButtonLabel = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SelectedButtonLabel"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutButtonName"});
    }

    void TouchLayoutsViewModel::TouchLayoutButtonName(hstring const& value)
    {
        if (!m_selectedButtonLabel || m_selectedButtonLabel.Subtitle() == value) return;
        m_selectedButtonLabel.Subtitle(value);
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"TouchLayoutButtonName"});
    }

    void TouchLayoutsViewModel::SelectedLayouts(Entry const& value)
    {
        if (m_selectedLayouts == value) return;
        m_selectedLayouts = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SelectedLayouts"});
    }
}
