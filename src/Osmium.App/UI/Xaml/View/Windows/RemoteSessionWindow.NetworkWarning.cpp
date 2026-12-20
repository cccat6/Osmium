#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/RemoteSessionWindow.xaml.h"

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml.Automation;
import Osmium.Core.LocalizationService;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    using ::winrt::Microsoft::UI::Xaml::Visibility;
    using ::winrt::Microsoft::UI::Xaml::RoutedEventArgs;
    using ::winrt::Windows::Foundation::IInspectable;

    void RemoteSessionWindow::SetShowConnectionWarnings(bool value)
    {
        m_showConnectionWarnings = value;
        if (!value) SetNetworkWarning(NetworkWarningKind::None);
    }

    void RemoteSessionWindow::RefreshNetworkWarningText()
    {
        using ::Osmium::Core::LocalizationService;
        ::winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
            DismissNetworkWarningButton(), LocalizationService::GetString(L"Session_DismissNetworkWarning"));
        NetworkWarningText().Text(LocalizationService::GetString(m_networkWarning.Kind == NetworkWarningKind::Bandwidth
            ? L"Session_BandwidthDropNotice" : L"Session_WeakNetworkNotice"));
    }

    void RemoteSessionWindow::SetNetworkWarning(NetworkWarningKind kind)
    {
        if (m_networkWarning.Kind == kind) return;
        m_networkWarning.Kind = kind;
        RefreshNetworkWarningText();
        NetworkWarningBanner().Visibility(kind == NetworkWarningKind::None ? Visibility::Collapsed : Visibility::Visible);
    }

    void RemoteSessionWindow::DismissNetworkWarning_Click(IInspectable const&, RoutedEventArgs const&)
    {
        m_networkWarning.Dismissed = true;
        m_networkWarning.BandwidthUntil = {};
        SetNetworkWarning(NetworkWarningKind::None);
    }

    void RemoteSessionWindow::UpdateNetworkWarning(::OsmiumClientStats const& stats, std::chrono::steady_clock::time_point now)
    {
        using namespace std::chrono;
        NetworkWarningState& state = m_networkWarning;
        const int route = stats.transportRoute;
        if ((state.Route > 0 && route > 0 && state.Route != route) || m_linkInterrupted)
        {
            state.PoorSamples.clear();
            state.LastSample = state.LastPoor = state.BandwidthUntil = {};
            state.BaselineRtt = 0;
            state.Weak = false;
        }
        if (route > 0) state.Route = route;
        const bool drop = m_hostStatus.BandwidthDrop;
        if (drop && !state.BandwidthSeen && !m_linkInterrupted && !state.Dismissed && m_showConnectionWarnings)
        {
            state.PoorSamples.clear();
            state.Weak = false;
            state.BandwidthUntil = now + seconds(2);
        }
        state.BandwidthSeen = drop;

        if (!m_linkInterrupted && (state.LastSample == steady_clock::time_point{} || now - state.LastSample >= milliseconds(250)) &&
            (stats.rttMs != 0 || stats.receivedPackets != 0 || stats.linkSilentMs != 0))
        {
            const milliseconds interval = state.LastSample == steady_clock::time_point{} ? milliseconds(0) :
                duration_cast<milliseconds>(now - state.LastSample);
            if (interval > seconds(2))
            {
                state.PoorSamples.clear();
                state.Weak = false;
                state.LastPoor = {};
                state.BaselineRtt = 0;
            }
            state.LastSample = now;
            const double rtt = stats.rttMs;
            bool spike = false;
            if (rtt > 0)
            {
                if (state.BaselineRtt == 0 || rtt < state.BaselineRtt) state.BaselineRtt = rtt;
                else state.BaselineRtt = std::min(rtt, state.BaselineRtt + interval.count() * 0.002);
                spike = rtt - state.BaselineRtt >= std::max(35.0, state.BaselineRtt * 0.5);
            }
            while (!state.PoorSamples.empty() && now - state.PoorSamples.front() > seconds(4)) state.PoorSamples.pop_front();
            if (!drop && now >= state.BandwidthUntil)
            {
                const bool poor = spike || rtt >= 150 || stats.packetLossPercent >= 3.0 ||
                    (rtt >= 100 && stats.packetLossPercent >= 2.0) || stats.linkSilentMs >= 600;
                if (poor)
                {
                    state.LastPoor = now;
                    state.PoorSamples.push_back(now);
                    if (state.PoorSamples.size() >= 3 || stats.linkSilentMs >= 1000) state.Weak = true;
                }
                else if (state.Weak && now - state.LastPoor >= seconds(6)) state.Weak = false;
            }
        }
        const bool fresh = state.LastSample != steady_clock::time_point{} && now - state.LastSample <= seconds(2);
        const NetworkWarningKind kind = !m_showConnectionWarnings || state.Dismissed || m_linkInterrupted ? NetworkWarningKind::None :
            now < state.BandwidthUntil ? NetworkWarningKind::Bandwidth :
            state.Weak && fresh && !drop ? NetworkWarningKind::Weak : NetworkWarningKind::None;
        SetNetworkWarning(kind);
    }
}
