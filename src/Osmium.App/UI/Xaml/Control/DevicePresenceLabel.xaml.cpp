#include "XamlWorkaround.h"
#include "UI/Xaml/Control/DevicePresenceLabel.xaml.h"
#include "UI/Xaml/Control/DevicePresenceLabel.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/DevicePresenceLabel.g.cpp")
#include "UI/Xaml/Control/DevicePresenceLabel.g.cpp"
#endif

import std;
import winrt.Windows.UI;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Automation;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;
    using namespace Microsoft::UI::Xaml::Media;

    namespace
    {
        struct TagColor final
        {
            std::wstring_view name;
            std::uint32_t light;
            std::uint32_t dark;
        };

        constexpr std::array tagColors{
            TagColor{L"blue", 0x0059A8, 0x82BFFF}, TagColor{L"green", 0x17663C, 0x7CDAA0},
            TagColor{L"orange", 0x974509, 0xFFC183}, TagColor{L"red", 0xA92932, 0xFF9DA4},
            TagColor{L"purple", 0x6943A5, 0xC6ADFF}};
    }

    DevicePresenceLabel::DevicePresenceLabel()
    {
        InitializeComponent();
        ActualThemeChanged([weak = get_weak()](auto const&, auto const&)
        {
            if (const auto self = weak.get()) self->RefreshTheme();
        });
    }

    bool DevicePresenceLabel::Update(hstring const& name, bool online, bool local, bool controlled,
                                     hstring const& tagColor, bool refresh)
    {
        if (!refresh && m_initialized && m_name == name && m_online == online && m_local == local &&
            m_controlled == controlled && m_tagColor == tagColor) return false;
        m_initialized = true;
        m_name = name;
        m_online = online;
        m_local = local;
        m_controlled = controlled;
        m_tagColor = tagColor;
        DeviceName().Text(name);
        VisualStateManager::GoToState(*this, controlled ? L"Controlled" : online ? L"Online" : L"Offline", false);
        DeviceBadge().Visibility(local || controlled ? Visibility::Visible : Visibility::Collapsed);
        using ::Osmium::Core::LocalizationService;
        const std::wstring badge = local ? LocalizationService::GetString(controlled ? L"Nav_LocalControlledBadge" : L"Nav_LocalDeviceBadge") :
            controlled ? LocalizationService::GetString(L"Nav_ControlledDeviceBadge") : std::wstring{};
        DeviceBadgeText().Text(hstring{badge});
        const std::wstring status = controlled ? badge : LocalizationService::GetString(online ? L"Status_Online" : L"Status_Offline");
        m_toolTipText = hstring{std::wstring(name) + L" - " + status};
        const hstring automationName = local && !controlled
            ? hstring{std::wstring(name) + L", " + badge + L", " + status}
            : m_toolTipText;
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(*this, automationName);
        RefreshTheme();
        return true;
    }

    void DevicePresenceLabel::RefreshTheme()
    {
        if (m_online || m_controlled)
        {
            for (const TagColor& tag : tagColors)
            {
                if (std::wstring_view(m_tagColor) != tag.name) continue;
                const std::uint32_t rgb = ActualTheme() == ElementTheme::Dark ? tag.dark : tag.light;
                const ::winrt::Windows::UI::Color color{255, static_cast<std::uint8_t>(rgb >> 16),
                    static_cast<std::uint8_t>(rgb >> 8), static_cast<std::uint8_t>(rgb)};
                DeviceName().Foreground(SolidColorBrush{color});
                return;
            }
        }
        DeviceName().ClearValue(TextBlock::ForegroundProperty());
    }
}
