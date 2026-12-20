#pragma once

import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Data;
#include "ViewModels/DeviceAnnotationDialogViewModel.g.h"

namespace winrt::Osmium::ViewModels::implementation
{
    struct DeviceAnnotationDialogViewModel : DeviceAnnotationDialogViewModelT<DeviceAnnotationDialogViewModel>
    {
        DeviceAnnotationDialogViewModel(hstring const& note, hstring const& tagColor);
        hstring Note() const { return m_note; }
        void Note(hstring const& value);
        int32_t ColorIndex() const noexcept { return m_colorIndex; }
        void ColorIndex(int32_t value);
        hstring ColorKey() const;
        hstring ErrorText() const { return m_errorText; }
        void ErrorText(hstring const& value);
        Microsoft::UI::Xaml::Visibility ErrorVisibility() const noexcept;
        event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(event_token const& token) noexcept;

    private:
        void Notify(wchar_t const* property);
        hstring m_note;
        hstring m_errorText;
        int32_t m_colorIndex{};
        event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}

namespace winrt::Osmium::ViewModels::factory_implementation
{
    struct DeviceAnnotationDialogViewModel : DeviceAnnotationDialogViewModelT<
        DeviceAnnotationDialogViewModel, implementation::DeviceAnnotationDialogViewModel> {};
}
