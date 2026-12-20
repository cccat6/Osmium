module Osmium.UI.Xaml.Services.DeviceSummaryFormatter;

import std;
import Osmium.Core.Engine;
import Osmium.Core.NativeEngineApi;
import Osmium.Core.DisplayService;
import Osmium.Core.LocalizationService;
import Osmium.Core.TextEncoding;

namespace Osmium::UI::Xaml::Services
{
    std::wstring FormatDeviceSummary(Osmium::Core::Engine::DeviceInventory const& inventory)
    {
        using Osmium::Core::LocalizationService;
        using Osmium::Core::DecodeUtf8;

        const Osmium::Core::FriendlyMonitorNames friendlyNames = Osmium::Core::GetFriendlyMonitorNamesByGdiDevice();
        std::wstring summary = LocalizationService::GetString(L"DeviceSummary_Displays");
        if (inventory.displays.empty()) summary += L"\n" + LocalizationService::GetString(L"Session_NoDisplays");
        for (const Osmium::Core::OsmiumDisplayInfo& display : inventory.displays)
            summary += L"\n" + Osmium::Core::FormatDisplayOption(display, friendlyNames);

        const std::wstring defaultLabel = LocalizationService::GetString(L"DeviceSummary_Default");
        summary += L"\n\n" + LocalizationService::GetString(L"DeviceSummary_Graphics");
        if (inventory.graphics.empty()) summary += L"\n" + LocalizationService::GetString(L"DeviceSummary_NoGraphics");
        for (const Osmium::Core::OsmiumGpuInfo& gpu : inventory.graphics)
        {
            summary += L"\n" + DecodeUtf8(gpu.name);
            if (gpu.isDefault) summary += L" · " + defaultLabel;
            summary += L" · " + LocalizationService::Format(L"DeviceSummary_VramFmt",
                std::array{std::to_wstring(gpu.dedicatedVideoMemoryMb)});
        }

        summary += L"\n\n" + LocalizationService::GetString(L"DeviceSummary_Microphones");
        if (inventory.microphones.empty()) summary += L"\n" + LocalizationService::GetString(L"DeviceSummary_NoMicrophones");
        for (const Osmium::Core::OsmiumAudioDeviceInfo& microphone : inventory.microphones)
        {
            summary += L"\n" + DecodeUtf8(microphone.name);
            if (microphone.isDefault) summary += L" · " + defaultLabel;
        }

        summary += L"\n\n" + LocalizationService::GetString(L"DeviceSummary_Controllers");
        if (inventory.controllers.empty()) summary += L"\n" + LocalizationService::GetString(L"DeviceSummary_NoControllers");
        for (const auto& [gamepad, state] : inventory.controllers)
        {
            summary += L"\n" + DecodeUtf8(gamepad.name);
            if (!state) continue;
            if (state->lastPressedButton >= 0)
                summary += L" · " + LocalizationService::Format(L"DeviceSummary_ButtonFmt",
                    std::array{std::to_wstring(state->lastPressedButton + 1)});
            if (state->lastMovedAxis >= 0)
            {
                summary += L" · " + LocalizationService::Format(L"DeviceSummary_AxisFmt",
                    std::array{std::to_wstring(state->lastMovedAxis + 1)});
                summary += state->lastMovedAxisDirection < 0 ? L" −" : L" +";
            }
        }

        summary += L"\n\n" + LocalizationService::GetString(L"DeviceSummary_Drivers");
        summary += L"\n" + LocalizationService::GetString(inventory.usbIpInstalled
            ? L"DeviceSummary_UsbInstalled" : L"DeviceSummary_UsbMissing");
        summary += L"\n" + LocalizationService::GetString(inventory.virtualDisplayReady
            ? L"DeviceSummary_DisplayReady" : inventory.virtualDisplayInstalled
                ? L"DeviceSummary_DisplayInstalled" : L"DeviceSummary_DisplayMissing");
        summary += L" · " + LocalizationService::Format(L"DeviceSummary_ActiveDisplaysFmt",
            std::array{std::to_wstring(inventory.activeVirtualDisplays)});
        return summary;
    }
}
