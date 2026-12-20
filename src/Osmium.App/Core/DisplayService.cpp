module;
#include <windows.h>
#include <winuser.h>
module Osmium.Core.DisplayService;

import std;
import Osmium.Core.LocalizationService;
import Osmium.Core.TextEncoding;
import Osmium.Core.NativeEngineApi;

namespace Osmium::Core
{
    namespace
    {
        bool EqualInsensitive(std::wstring_view a, std::wstring_view b)
        {
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (std::towlower(a[i]) != std::towlower(b[i])) return false;
            return true;
        }

        std::wstring ExtractGdiDeviceName(std::wstring_view displayName)
        {
            constexpr std::wstring_view prefix = L"\\\\.\\DISPLAY";
            for (std::size_t i = 0; i + prefix.size() < displayName.size(); ++i)
            {
                if (!EqualInsensitive(displayName.substr(i, prefix.size()), prefix)) continue;
                auto end = i + prefix.size();
                while (end < displayName.size() && displayName[end] >= L'0' && displayName[end] <= L'9') ++end;
                if (end > i + prefix.size()) return std::wstring(displayName.substr(i, end - i));
            }
            return std::wstring(displayName);
        }
    }

    FriendlyMonitorNames GetFriendlyMonitorNamesByGdiDevice()
    {
        FriendlyMonitorNames result;
        UINT32 pathCount{}, modeCount{};
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS || !pathCount || !modeCount)
            return result;
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
        if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) != ERROR_SUCCESS)
            return result;
        for (UINT32 i = 0; i < pathCount; ++i)
        {
            const auto& path = paths[i];
            DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
            source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
            source.header.size = sizeof(source);
            source.header.adapterId = path.sourceInfo.adapterId;
            source.header.id = path.sourceInfo.id;
            if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS) continue;
            DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
            target.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
            target.header.size = sizeof(target);
            target.header.adapterId = path.targetInfo.adapterId;
            target.header.id = path.targetInfo.id;
            if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS) continue;
            std::wstring friendly(target.monitorFriendlyDeviceName);
            const auto trim = friendly.find_first_not_of(L" \t\r\n");
            if (trim == std::wstring::npos) continue;
            const auto end = friendly.find_last_not_of(L" \t\r\n");
            friendly = friendly.substr(trim, end - trim + 1);
            if (!std::ranges::search(friendly, std::wstring_view{L"Generic"}, [](wchar_t left, wchar_t right)
                { return std::towlower(left) == std::towlower(right); }).empty()) continue;
            const std::wstring device(source.viewGdiDeviceName);
            const FriendlyMonitorNames::iterator existing = std::ranges::find_if(result,
                [&device](FriendlyMonitorNames::value_type const& entry) { return EqualInsensitive(entry.first, device); });
            if (existing == result.end()) result.emplace_back(device, std::move(friendly));
            else existing->second = std::move(friendly);
        }
        return result;
    }

    std::wstring FormatDisplayOption(OsmiumDisplayInfo const& display, FriendlyMonitorNames const& friendlyNames)
    {
        std::wstring name = DecodeUtf8(display.name);
        const auto gdiName = ExtractGdiDeviceName(name);
        std::wstring friendly;
        for (auto const& [device, value] : friendlyNames)
            if (EqualInsensitive(device, gdiName)) { friendly = value; break; }
        const std::wstring number = std::to_wstring(display.index + 1);
        const std::wstring width = std::to_wstring(display.width);
        const std::wstring height = std::to_wstring(display.height);
        const std::wstring refresh = std::to_wstring(display.refreshRate);
        const std::wstring primary = display.isPrimary ? LocalizationService::GetString(L"Host_PrimaryTag") : L"";
        if (!friendly.empty())
        {
            const std::array<std::wstring, 6> args{number, friendly, width, height, refresh, primary};
            return LocalizationService::Format(L"Host_DisplayItemNamedFmt", args);
        }
        const std::array<std::wstring, 5> args{number, width, height, refresh, primary};
        return LocalizationService::Format(L"Host_DisplayItemSimpleFmt", args);
    }
}
