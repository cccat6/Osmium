#include "XamlWorkaround.h"
#include "UI/Xaml/Control/DevicePresenceLabel.xaml.h"
#include "UI/Xaml/Control/DevicePresenceLabel.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/DevicePresenceLabel.g.cpp")
#include "UI/Xaml/Control/DevicePresenceLabel.g.cpp"
#endif

import std;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Automation;
import Osmium.Core.LocalizationService;
import Osmium.Core.DeviceAnnotations;

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;

    DevicePresenceLabel::DevicePresenceLabel()
    {
        InitializeComponent();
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
        DeviceIcon().Opacity(online || local ? 1.0 : 0.55);
        VisualStateManager::GoToState(*this, controlled ? L"Controlled" : online ? L"Online" : L"Offline", false);
        DeviceBadge().Visibility(local || controlled ? Visibility::Visible : Visibility::Collapsed);
        using ::Osmium::Core::LocalizationService;
        const std::wstring badge = local ? LocalizationService::GetString(controlled ? L"Nav_LocalControlledBadge" : L"Nav_LocalDeviceBadge") :
            controlled ? LocalizationService::GetString(L"Nav_ControlledDeviceBadge") : std::wstring{};
        DeviceBadgeText().Text(hstring{ badge });
        const std::wstring status = controlled ? badge : LocalizationService::GetString(online ? L"Status_Online" : L"Status_Offline");
        m_toolTipText = hstring{ std::wstring(name) + L" - " + status };
        const hstring automationName = local && !controlled
            ? hstring{ std::wstring(name) + L", " + badge + L", " + status }
        : m_toolTipText;
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(*this, automationName);
        UpdateTagColor();
        return true;
    }

    void DevicePresenceLabel::UpdateTagColor()
    {
        const bool hasTag = (m_online || m_controlled) && !m_tagColor.empty() &&
            ::Osmium::Core::IsDeviceTagColor(std::wstring_view(m_tagColor));
        VisualStateManager::GoToState(*this, hasTag ? m_tagColor : hstring{ L"NoTag" }, false);
    }
}
