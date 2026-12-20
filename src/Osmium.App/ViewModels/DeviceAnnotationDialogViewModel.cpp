#include "XamlWorkaround.h"
#include "ViewModels/DeviceAnnotationDialogViewModel.h"
#if __has_include("ViewModels/DeviceAnnotationDialogViewModel.g.cpp")
#include "ViewModels/DeviceAnnotationDialogViewModel.g.cpp"
#endif

import std;
import Osmium.Core.DeviceAnnotations;

namespace winrt::Osmium::ViewModels::implementation
{
    DeviceAnnotationDialogViewModel::DeviceAnnotationDialogViewModel(hstring const& note, hstring const& tagColor)
        : m_note(note)
    {
        for (std::size_t i = 0; i < ::Osmium::Core::DeviceTagColors.size(); ++i)
            if (::Osmium::Core::DeviceTagColors[i] == std::wstring_view(tagColor))
            {
                m_colorIndex = static_cast<int32_t>(i);
                break;
            }
    }

    void DeviceAnnotationDialogViewModel::Notify(wchar_t const* property)
    {
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{property});
    }

    void DeviceAnnotationDialogViewModel::Note(hstring const& value)
    {
        if (m_note == value) return;
        m_note = value;
        Notify(L"Note");
    }

    void DeviceAnnotationDialogViewModel::ColorIndex(int32_t value)
    {
        if (value < 0 || static_cast<std::size_t>(value) >= ::Osmium::Core::DeviceTagColors.size() || m_colorIndex == value) return;
        m_colorIndex = value;
        Notify(L"ColorIndex");
        Notify(L"ColorKey");
    }

    hstring DeviceAnnotationDialogViewModel::ColorKey() const
    {
        return hstring{::Osmium::Core::DeviceTagColors[static_cast<std::size_t>(m_colorIndex)]};
    }

    void DeviceAnnotationDialogViewModel::ErrorText(hstring const& value)
    {
        if (m_errorText == value) return;
        m_errorText = value;
        Notify(L"ErrorText");
        Notify(L"ErrorVisibility");
    }

    Microsoft::UI::Xaml::Visibility DeviceAnnotationDialogViewModel::ErrorVisibility() const noexcept
    {
        return m_errorText.empty() ? Microsoft::UI::Xaml::Visibility::Collapsed : Microsoft::UI::Xaml::Visibility::Visible;
    }

    event_token DeviceAnnotationDialogViewModel::PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler)
    {
        return m_propertyChanged.add(handler);
    }

    void DeviceAnnotationDialogViewModel::PropertyChanged(event_token const& token) noexcept
    {
        m_propertyChanged.remove(token);
    }
}
