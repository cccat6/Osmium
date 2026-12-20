#include "XamlWorkaround.h"
#include "UI/Xaml/Control/VolumeSliderMenuItem.h"
#if __has_include("UI/Xaml/Control/VolumeSliderMenuItem.g.cpp")
#include "UI/Xaml/Control/VolumeSliderMenuItem.g.cpp"
#endif

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    VolumeSliderMenuItem::VolumeSliderMenuItem()
    {
        DefaultStyleKey(::winrt::box_value(::winrt::xaml_typename<class_type>()));
        IsTabStop(false);
        UseSystemFocusVisuals(false);
    }

    double VolumeSliderMenuItem::Volume()
    {
        return m_slider ? m_slider.Value() : m_volume;
    }

    void VolumeSliderMenuItem::Volume(double value)
    {
        m_volume = value;
        SetSliderValue();
    }

    ::winrt::hstring VolumeSliderMenuItem::ValueLabel()
    {
        return m_valueLabel;
    }

    void VolumeSliderMenuItem::ValueLabel(::winrt::hstring const& value)
    {
        m_valueLabel = value;
        if (m_valueText) m_valueText.Text(m_valueLabel);
    }

    ::winrt::event_token VolumeSliderMenuItem::VolumeChanged(::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventHandler const& handler)
    {
        return m_volumeChanged.add(handler);
    }

    void VolumeSliderMenuItem::VolumeChanged(::winrt::event_token const& token) noexcept
    {
        m_volumeChanged.remove(token);
    }

    void VolumeSliderMenuItem::SetSliderValue()
    {
        if (!m_slider) return;
        struct RestoreFlag
        {
            bool& flag;
            bool previous;
            ~RestoreFlag() { flag = previous; }
        } restore{m_syncingValue, std::exchange(m_syncingValue, true)};
        m_slider.Value(m_volume);
    }

    void VolumeSliderMenuItem::OnApplyTemplate()
    {
        m_sliderChanged.revoke();
        m_slider = nullptr;
        m_valueText = nullptr;
        VolumeSliderMenuItemT<VolumeSliderMenuItem>::OnApplyTemplate();
        m_slider = GetTemplateChild(L"PART_Slider").try_as<::winrt::Microsoft::UI::Xaml::Controls::Slider>();
        m_valueText = GetTemplateChild(L"PART_Value").try_as<::winrt::Microsoft::UI::Xaml::Controls::TextBlock>();
        if (m_slider)
        {
            m_sliderChanged = m_slider.ValueChanged(::winrt::auto_revoke, { get_weak(), &VolumeSliderMenuItem::OnSliderValueChanged });
            SetSliderValue();
        }
        if (m_valueText) m_valueText.Text(m_valueLabel);
    }

    void VolumeSliderMenuItem::OnSliderValueChanged(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const& args)
    {
        if (m_syncingValue)
        {
            return;
        }

        m_volume = args.NewValue();
        m_volumeChanged(*this, args);
    }
}
