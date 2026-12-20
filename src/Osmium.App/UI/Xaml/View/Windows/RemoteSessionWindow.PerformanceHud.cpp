#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/RemoteSessionWindow.xaml.h"

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml.Controls;
import Osmium.Core.LocalizationService;
import Osmium.Core.SettingsService;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    namespace
    {
        template<std::size_t N>
        std::wstring StatisticName(const char (&value)[N])
        {
            const char* const end = std::find(value, value + N, '\0');
            if (end == value) return L"--";
            try { return std::wstring(::winrt::to_hstring(std::string_view(value, static_cast<std::size_t>(end - value)))); }
            catch (const ::winrt::hresult_error&) { return L"--"; }
        }
    }

    void RemoteSessionWindow::RefreshPerformanceHudResources()
    {
        using ::Osmium::Core::LocalizationService;
        m_hudStrings.m_routes = {LocalizationService::GetString(L"Assist_Connecting"),
            LocalizationService::GetString(L"Session_RouteLan"), LocalizationService::GetString(L"Session_RouteIpv6"),
            LocalizationService::GetString(L"Session_RouteDirect"), LocalizationService::GetString(L"Session_RouteRelay")};
        m_hudStrings.m_connection = LocalizationService::GetString(L"Session_OsdConnTypeFmt");
        m_hudStrings.m_latency = LocalizationService::GetString(L"Session_OsdLatencyFmt");
        m_hudStrings.m_nativeResolution = LocalizationService::GetString(L"Session_OsdNativeResFmt");
        m_hudStrings.m_streamResolution = LocalizationService::GetString(L"Session_OsdStreamResFmt");
        m_hudStrings.m_fps = LocalizationService::GetString(L"Session_OsdFpsFmt");
        m_hudStrings.m_bitrate = LocalizationService::GetString(L"Session_OsdBitrateFmt");
        m_hudStrings.m_loss = LocalizationService::GetString(L"Session_OsdPacketLossSimpleFmt");
        m_hudStrings.m_detailedLoss = LocalizationService::GetString(L"Session_OsdPacketLossDetailedFmt");
        m_hudStrings.m_decode = LocalizationService::GetString(L"Session_OsdDecodeFmt");
        m_hudStrings.m_codec = LocalizationService::GetString(L"Session_OsdCodecFmt");
        m_hudStrings.m_duration = LocalizationService::GetString(L"Session_OsdDurationFmt");
    }

    void RemoteSessionWindow::UpdatePerformanceHud(::OsmiumClientStats const& stats, std::int64_t elapsedSeconds)
    {
        using ::Osmium::Core::LocalizationService;
        const std::size_t route = stats.transportRoute >= 1 && stats.transportRoute <= 4 ? static_cast<std::size_t>(stats.transportRoute) : 0;
        const std::int32_t nativeWidth = stats.nativeWidth > 0 ? stats.nativeWidth : m_hostStatus.NativeWidth;
        const std::int32_t nativeHeight = stats.nativeHeight > 0 ? stats.nativeHeight : m_hostStatus.NativeHeight;
        std::wstring text = LocalizationService::FormatText(m_hudStrings.m_connection,
            std::span<const std::wstring>{&m_hudStrings.m_routes[route], 1});
        text += L"\n" + LocalizationService::FormatText(m_hudStrings.m_latency, std::array{std::to_wstring(stats.rttMs)});
        text += L"  " + LocalizationService::FormatText(m_hudStrings.m_nativeResolution,
            std::array{std::to_wstring(nativeWidth), std::to_wstring(nativeHeight)});
        text += L"\n" + LocalizationService::FormatText(m_hudStrings.m_fps, std::array{std::format(L"{:.1f}", stats.fps)});
        text += L"  " + LocalizationService::FormatText(m_hudStrings.m_bitrate, std::array{std::format(L"{:.2f}", stats.bitrateMbps)});
        if (m_osdDetailLevel != ::Osmium::Core::OsdDetailLevel::Compact)
        {
            text += L"\n" + LocalizationService::FormatText(m_hudStrings.m_streamResolution,
                std::array{std::to_wstring(stats.videoWidth > 0 ? stats.videoWidth : nativeWidth),
                           std::to_wstring(stats.videoHeight > 0 ? stats.videoHeight : nativeHeight)});
            const std::wstring loss = std::format(L"{:.2f}", stats.packetLossPercent);
            const std::wstring drops = std::to_wstring(stats.droppedFrames);
            if (m_osdDetailLevel == ::Osmium::Core::OsdDetailLevel::Detailed)
            {
                text += L"  " + LocalizationService::FormatText(m_hudStrings.m_detailedLoss,
                    std::array{loss, std::to_wstring(stats.lostPackets), std::to_wstring(stats.receivedPackets + stats.lostPackets), drops});
                text += L"\n" + LocalizationService::FormatText(m_hudStrings.m_decode, std::array{std::format(L"{:.1f}", stats.decodeLatencyMs)});
                text += L"  " + LocalizationService::FormatText(m_hudStrings.m_codec,
                    std::array{StatisticName(stats.codecName), StatisticName(stats.decoderName),
                               std::wstring(stats.enableHdr ? L"HDR10" : L"SDR"), std::wstring(stats.enableYuv444 ? L"YUV444" : L"YUV420")});
            }
            else
                text += L"  " + LocalizationService::FormatText(m_hudStrings.m_loss, std::array{loss, drops});
        }
        const std::wstring duration = std::format(L"{:02}:{:02}:{:02}", elapsedSeconds / 3600,
            elapsedSeconds / 60 % 60, elapsedSeconds % 60);
        text += L"\n" + LocalizationService::FormatText(m_hudStrings.m_duration, std::array{duration});
        m_viewModel.StatsText(hstring{text});
    }

    void RemoteSessionWindow::UpdatePerformanceHudMenu()
    {
        using ::Osmium::Core::OsdDetailLevel;
        HudCompactItem().IsChecked(m_osdDetailLevel == OsdDetailLevel::Compact);
        HudStandardItem().IsChecked(m_osdDetailLevel == OsdDetailLevel::Standard);
        HudDetailedItem().IsChecked(m_osdDetailLevel == OsdDetailLevel::Detailed);
    }

    winrt::event_token RemoteSessionWindow::PerformanceHudPreferenceChanged(
        winrt::Windows::Foundation::EventHandler<winrt::Windows::Foundation::IInspectable> const& handler)
    {
        return m_performanceHudPreferenceChanged.add(handler);
    }

    void RemoteSessionWindow::PerformanceHudPreferenceChanged(winrt::event_token const& token)
    {
        m_performanceHudPreferenceChanged.remove(token);
    }

    void RemoteSessionWindow::SetPerformanceHudVisible(bool visible)
    {
        const bool previous = m_viewModel.ShowStats();
        if (previous == visible) return;
        try
        {
            ::Osmium::Core::SettingsService(::Osmium::Core::ExecutableDirectory()).SavePerformanceOverlay(visible);
        }
        catch (const ::winrt::hresult_error& error)
        {
            PerformanceHudToggle().IsChecked(previous);
            OutputDebugStringW((L"Could not save performance HUD preference: " + std::wstring(error.message()) + L"\r\n").c_str());
            return;
        }
        catch (const std::exception& error)
        {
            PerformanceHudToggle().IsChecked(previous);
            OutputDebugStringA(error.what());
            return;
        }
        m_viewModel.ShowStats(visible);
        LayoutOsdPositions();
        m_performanceHudPreferenceChanged(*this, box_value(visible));
    }

    void RemoteSessionWindow::PerformanceHudToggle_Click(
        ::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        SetPerformanceHudVisible(PerformanceHudToggle().IsChecked());
    }

    void RemoteSessionWindow::PerformanceHudDetail_Click(
        ::winrt::Windows::Foundation::IInspectable const& sender, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        using ::Osmium::Core::OsdDetailLevel;
        using ::winrt::Microsoft::UI::Xaml::Controls::RadioMenuFlyoutItem;
        const RadioMenuFlyoutItem item = sender.as<RadioMenuFlyoutItem>();
        const hstring tag = unbox_value<hstring>(item.Tag());
        if (tag != L"0" && tag != L"1" && tag != L"2") return;
        const OsdDetailLevel previous = m_osdDetailLevel;
        m_osdDetailLevel = tag == L"0" ? OsdDetailLevel::Compact : tag == L"2" ? OsdDetailLevel::Detailed : OsdDetailLevel::Standard;
        try
        {
            ::Osmium::Core::SettingsService(::Osmium::Core::ExecutableDirectory()).SaveOsdDetailLevel(m_osdDetailLevel);
        }
        catch (const ::winrt::hresult_error& error)
        {
            m_osdDetailLevel = previous;
            OutputDebugStringW((L"Could not save HUD detail: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
        catch (const std::exception& error)
        {
            m_osdDetailLevel = previous;
            OutputDebugStringA(error.what());
        }
        UpdatePerformanceHudMenu();
    }
}
