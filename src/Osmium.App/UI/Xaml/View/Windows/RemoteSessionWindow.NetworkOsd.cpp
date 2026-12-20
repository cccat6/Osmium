#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/RemoteSessionWindow.xaml.h"

import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Shapes;
import Osmium.Core.Engine;
import Osmium.Core.LocalizationService;
import Osmium.Core.SettingsService;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;
    using namespace Microsoft::UI::Xaml::Media;
    using winrt::Windows::Foundation::IInspectable;
    using winrt::Windows::Foundation::Point;
    using ::Osmium::Core::LocalizationService;
    using ::Osmium::Core::NetworkOsdSize;

    namespace
    {
        constexpr auto HistoryDuration = std::chrono::seconds(30);
        constexpr auto SampleInterval = std::chrono::milliseconds(500);

        void AddSegment(PathFigure const& figure, Point point)
        {
            LineSegment segment;
            segment.Point(point);
            figure.Segments().Append(segment);
        }

        void AddLine(PathGeometry const& geometry, Point begin, Point end)
        {
            PathFigure line;
            line.IsFilled(false);
            line.StartPoint(begin);
            AddSegment(line, end);
            geometry.Figures().Append(line);
        }
    }

    void RemoteSessionWindow::InitializeNetworkOsd()
    {
        m_networkGrid = PathGeometry{};
        m_networkTrace = PathGeometry{};
        m_networkArea = PathGeometry{};
        NetworkOsdGridLines().Data(m_networkGrid);
        NetworkOsdLine().Data(m_networkTrace);
        NetworkOsdArea().Data(m_networkArea);
        NetworkOsdTitle().Text(LocalizationService::GetString(L"Session_NetworkOsdTitle"));
        NetworkOsdToggleItem().Text(LocalizationService::GetString(L"Session_NetworkOsd"));
        NetworkOsdSizeMenu().Text(LocalizationService::GetString(L"Session_NetworkOsdSize"));
        NetworkOsdSmallItem().Text(LocalizationService::GetString(L"Session_NetworkOsdSmall"));
        NetworkOsdMediumItem().Text(LocalizationService::GetString(L"Session_NetworkOsdMedium"));
        NetworkOsdLargeItem().Text(LocalizationService::GetString(L"Session_NetworkOsdLarge"));
        UpdateNetworkOsdMenu();
        const auto layout = [weak = get_weak()](auto const&, auto const&)
        {
            if (auto self = weak.get()) self->LayoutNetworkOsd();
        };
        VideoStage().SizeChanged(layout);
        NetworkOsdPlot().SizeChanged([weak = get_weak()](auto const&, auto const&)
        {
            if (auto self = weak.get()) self->DrawNetworkOsd();
        });
    }

    void RemoteSessionWindow::UpdateNetworkOsdMenu()
    {
        NetworkOsdToggleItem().IsChecked(m_showNetworkOsd);
        NetworkOsdSizeMenu().IsEnabled(m_showNetworkOsd);
        NetworkOsdSmallItem().IsChecked(m_networkOsdSize == NetworkOsdSize::Small);
        NetworkOsdMediumItem().IsChecked(m_networkOsdSize == NetworkOsdSize::Medium);
        NetworkOsdLargeItem().IsChecked(m_networkOsdSize == NetworkOsdSize::Large);
    }

    void RemoteSessionWindow::SaveNetworkOsd() noexcept
    {
        try { ::Osmium::Core::SettingsService(::Osmium::Core::ExecutableDirectory()).SaveNetworkOsd(m_showNetworkOsd, m_networkOsdSize); }
        catch (...) {}
    }

    void RemoteSessionWindow::NetworkOsdToggle_Click(IInspectable const&, RoutedEventArgs const&)
    {
        m_showNetworkOsd = NetworkOsdToggleItem().IsChecked();
        ClearNetworkOsd();
        SaveNetworkOsd();
        UpdateNetworkOsdMenu();
        LayoutNetworkOsd();
        if (m_showNetworkOsd && m_session) SampleNetworkOsd(m_session->ReadSnapshot().stats);
    }

    void RemoteSessionWindow::NetworkOsdSize_Click(IInspectable const&, RoutedEventArgs const&)
    {
        m_networkOsdSize = NetworkOsdSmallItem().IsChecked() ? NetworkOsdSize::Small :
            NetworkOsdLargeItem().IsChecked() ? NetworkOsdSize::Large : NetworkOsdSize::Medium;
        SaveNetworkOsd();
        UpdateNetworkOsdMenu();
        LayoutNetworkOsd();
    }

    void RemoteSessionWindow::LayoutNetworkOsd()
    {
        const bool visible = m_showNetworkOsd && m_firstFrame && !m_closed;
        auto overlay = NetworkOsdBorder();
        overlay.Visibility(visible ? Visibility::Visible : Visibility::Collapsed);
        if (!visible) return;

        const double fontSize = m_networkOsdSize == NetworkOsdSize::Small ? 10 :
            m_networkOsdSize == NetworkOsdSize::Large ? 13 : 11;
        NetworkOsdTitle().FontSize(fontSize);
        NetworkOsdLatency().FontSize(fontSize);
        NetworkOsdBitrate().FontSize(fontSize - 1);
        NetworkOsdLoss().FontSize(fontSize - 1);
        LayoutOsdPositions();
    }

    void RemoteSessionWindow::SampleNetworkOsd(OsmiumClientStats const& stats)
    {
        if (!m_showNetworkOsd || !m_firstFrame || m_closed) return;
        const auto now = std::chrono::steady_clock::now();
        if (!m_networkSamples.empty() && now - m_networkSamples.back().Time < SampleInterval) return;
        const std::uint32_t rtt = stats.linkSilentMs < 1500 ? stats.rttMs : 0;
        m_networkSamples.push_back({now, rtt, stats.transportRoute});
        while (now - m_networkSamples.front().Time > HistoryDuration) m_networkSamples.pop_front();

        NetworkOsdLatency().Text(rtt ? std::to_wstring(rtt) + L" ms" : std::wstring(L"—"));
        const std::array bitrate{std::format(L"{:.1f}", std::max(0.0, static_cast<double>(stats.bitrateMbps)))};
        const std::array loss{std::format(L"{:.1f}", stats.packetLossPercent)};
        NetworkOsdBitrate().Text(LocalizationService::Format(L"Session_NetworkOsdBitrateFmt", bitrate));
        NetworkOsdLoss().Text(LocalizationService::Format(L"Session_NetworkOsdLossFmt", loss));
        LayoutNetworkOsd();
        DrawNetworkOsd();
    }

    void RemoteSessionWindow::ClearNetworkOsd()
    {
        m_networkSamples.clear();
        m_networkPoints.clear();
        m_networkRuns.clear();
        m_networkTrace.Figures().Clear();
        m_networkArea.Figures().Clear();
    }

    void RemoteSessionWindow::NetworkOsdRun::Resize(std::size_t count)
    {
        while (Curves.size() < count)
        {
            const BezierSegment line, area;
            Line.Segments().Append(line);
            Area.Segments().InsertAt(static_cast<std::uint32_t>(Curves.size() + 1), area);
            Curves.emplace_back(line, area);
        }
        while (Curves.size() > count)
        {
            Line.Segments().RemoveAt(static_cast<std::uint32_t>(Curves.size() - 1));
            Area.Segments().RemoveAt(static_cast<std::uint32_t>(Curves.size()));
            Curves.pop_back();
        }
    }

    void RemoteSessionWindow::DrawNetworkOsdRun(std::size_t index, std::span<const Point> points, float height, bool filled)
    {
        if (index == m_networkRuns.size())
        {
            NetworkOsdRun run;
            run.Line = PathFigure{};
            run.Line.IsFilled(false);
            run.Area = PathFigure{};
            run.Area.IsClosed(true);
            run.Start = LineSegment{};
            run.End = LineSegment{};
            run.Area.Segments().Append(run.Start);
            run.Area.Segments().Append(run.End);
            m_networkTrace.Figures().Append(run.Line);
            m_networkArea.Figures().Append(run.Area);
            m_networkRuns.push_back(std::move(run));
        }
        NetworkOsdRun& run = m_networkRuns[index];
        run.Resize(points.size() - 1);
        run.Area.IsFilled(filled);
        run.Line.StartPoint(points.front());
        run.Start.Point(points.front());
        run.Area.StartPoint(Point{points.front().X, height});
        run.End.Point(Point{points.back().X, height});
        for (std::size_t i = 1; i < points.size(); ++i)
        {
            const Point start = points[i - 1], end = points[i];
            const float step = (end.X - start.X) / 3;
            const float low = std::min(start.Y, end.Y), high = std::max(start.Y, end.Y);
            const float before = points[i > 1 ? i - 2 : 0].Y, after = points[std::min(i + 1, points.size() - 1)].Y;
            const Point first{start.X + step, std::clamp(start.Y + (end.Y - before) / 6, low, high)};
            const Point second{end.X - step, std::clamp(end.Y - (after - start.Y) / 6, low, high)};
            const auto& [line, area] = run.Curves[i - 1];
            line.Point1(first); area.Point1(first);
            line.Point2(second); area.Point2(second);
            line.Point3(end); area.Point3(end);
        }
    }

    void RemoteSessionWindow::DrawNetworkOsd()
    {
        const float width = static_cast<float>(NetworkOsdPlot().ActualWidth());
        const float height = static_cast<float>(NetworkOsdPlot().ActualHeight());
        if (!m_showNetworkOsd || width < 2 || height < 2) return;
        if (width != m_networkGridWidth || height != m_networkGridHeight)
        {
            m_networkGridWidth = width;
            m_networkGridHeight = height;
            m_networkGrid.Figures().Clear();
            for (int i = 1; i < 5; ++i)
            {
                const float x = width * static_cast<float>(i) / 5;
                AddLine(m_networkGrid, Point{x, 0}, Point{x, height});
            }
            for (int i = 1; i < 4; ++i)
            {
                const float y = height * static_cast<float>(i) / 4;
                AddLine(m_networkGrid, Point{0, y}, Point{width, y});
            }
        }
        if (m_networkSamples.empty()) return;
        const auto end = m_networkSamples.back().Time;
        const std::uint32_t highest = std::ranges::max(m_networkSamples, {}, &NetworkSample::Rtt).Rtt;
        const float maximum = std::max(20.0f, static_cast<float>(highest) * 1.15f);
        std::size_t runCount = 0;
        m_networkPoints.clear();
        const auto finish = [&]
        {
            if (m_networkPoints.empty()) return;
            const bool filled = m_networkPoints.size() > 1;
            if (!filled)
            {
                const Point marker = m_networkPoints.front();
                m_networkPoints.front().X = std::max(0.0f, marker.X - 1);
                m_networkPoints.emplace_back(std::min(width, marker.X + 1), marker.Y);
            }
            DrawNetworkOsdRun(runCount++, m_networkPoints, height, filled);
            m_networkPoints.clear();
        };
        int route = 0;
        for (const NetworkSample& sample : m_networkSamples)
        {
            if (!sample.Rtt || sample.Route != route) finish();
            route = sample.Route;
            if (!sample.Rtt) continue;
            const float age = std::chrono::duration<float>(end - sample.Time).count();
            const float x = width * (1 - age / std::chrono::duration<float>(HistoryDuration).count());
            const float y = height - 1 - (height - 2) * static_cast<float>(sample.Rtt) / maximum;
            m_networkPoints.emplace_back(x, y);
        }
        finish();
        while (m_networkRuns.size() > runCount)
        {
            const std::uint32_t last = static_cast<std::uint32_t>(m_networkRuns.size() - 1);
            m_networkTrace.Figures().RemoveAt(last);
            m_networkArea.Figures().RemoveAt(last);
            m_networkRuns.pop_back();
        }
    }

    void RemoteSessionWindow::AutomaticRelayFallback_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_session || m_closed) return;
        m_automaticRelayFallback = AutomaticRelayFallbackItem().IsChecked();
        try { m_session->SetAutomaticRelayFallback(m_automaticRelayFallback); } catch (...) {}
        try
        {
            ::Osmium::Core::SettingsService settings(::Osmium::Core::ExecutableDirectory());
            auto preferences = settings.ReadSettings();
            preferences.AutomaticRelayFallback = m_automaticRelayFallback;
            settings.SaveSettings(preferences);
        }
        catch (...) {}
    }


}
