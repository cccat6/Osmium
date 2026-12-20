#pragma once

import winrt_base;
import winrt.Microsoft.UI.Xaml.Controls;
#include "UI/Xaml/Control/DevicePresenceLabel.g.h"

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    struct DevicePresenceLabel : DevicePresenceLabelT<DevicePresenceLabel>
    {
        DevicePresenceLabel();
        bool Update(hstring const& name, bool online, bool local, bool controlled, hstring const& tagColor, bool refresh);
        hstring ToolTipText() const
        {
            return m_toolTipText;
        }

    private:
        void UpdateTagColor();
        hstring m_name;
        hstring m_tagColor;
        hstring m_toolTipText;
        bool m_online{};
        bool m_local{};
        bool m_controlled{};
        bool m_initialized{};
    };
}

namespace winrt::Osmium::UI::Xaml::Control::factory_implementation
{
    struct DevicePresenceLabel : DevicePresenceLabelT<DevicePresenceLabel, implementation::DevicePresenceLabel>
    {
    };
}
