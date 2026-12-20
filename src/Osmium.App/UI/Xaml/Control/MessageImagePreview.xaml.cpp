#include "XamlWorkaround.h"
#include "UI/Xaml/Control/MessageImagePreview.xaml.h"
#include "UI/Xaml/Control/MessageImagePreview.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/MessageImagePreview.g.cpp")
#include "UI/Xaml/Control/MessageImagePreview.g.cpp"
#endif

import winrt.Microsoft.UI.Xaml.Automation;
import winrt.Windows.UI.ViewManagement;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    using namespace ::winrt::Microsoft::UI::Xaml;
    using namespace ::winrt::Microsoft::UI::Xaml::Media::Animation;

    MessageImagePreview::MessageImagePreview()
    {
        InitializeComponent();
    }

    void MessageImagePreview::SetDescription(hstring const& description)
    {
        m_description = description;
        RefreshLocalizedLabels();
    }

    void MessageImagePreview::RefreshLocalizedLabels()
    {
        FailureText().Text(m_description.empty()
            ? hstring{::Osmium::Core::LocalizationService::GetString(L"MessageCenter_ImageFailed")} : m_description);
        if (!m_description.empty())
            ::winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(PreviewImage(), m_description);
    }

    void MessageImagePreview::Preview_Loaded(::winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        try
        {
            if (!::winrt::Windows::UI::ViewManagement::UISettings{}.AnimationsEnabled())
            {
                PreviewImage().OpacityTransition(nullptr);
                return;
            }
            if (LoadingPlaceholder().Visibility() != Visibility::Visible || m_pulse) return;
            m_pulse = Resources().Lookup(box_value(L"LoadingPulse")).as<Storyboard>();
            const Timeline animation = m_pulse.Children().GetAt(0);
            Storyboard::SetTarget(animation, LoadingPlaceholder());
            m_pulse.Begin();
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
    }

    void MessageImagePreview::Preview_Unloaded(::winrt::Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        StopPulse();
    }

    void MessageImagePreview::StopPulse() noexcept
    {
        if (!m_pulse) return;
        try { m_pulse.Stop(); }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        m_pulse = nullptr;
    }

    void MessageImagePreview::SetImage(::winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage const& image)
    {
        StopPulse();
        PreviewImage().Source(image);
        LoadingPlaceholder().Visibility(Visibility::Collapsed);
        FailureText().Visibility(Visibility::Collapsed);
        PreviewImage().Opacity(1);
    }

    void MessageImagePreview::ShowFailure()
    {
        StopPulse();
        PreviewImage().Visibility(Visibility::Collapsed);
        LoadingPlaceholder().Visibility(Visibility::Collapsed);
        FailureText().Visibility(Visibility::Visible);
    }
}
