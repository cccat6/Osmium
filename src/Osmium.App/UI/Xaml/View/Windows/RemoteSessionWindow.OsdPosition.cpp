#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/RemoteSessionWindow.xaml.h"

import std;
import winrt_base;
import winrt.Microsoft.UI.Input;
import winrt.Microsoft.UI.Xaml.Media;
import Osmium.Core.DeviceIdentity;
import Osmium.Core.SettingsService;
import Osmium.Core.Engine;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    using namespace ::winrt::Microsoft::UI::Xaml;
    using namespace ::winrt::Microsoft::UI::Xaml::Controls;
    using namespace ::winrt::Microsoft::UI::Xaml::Input;
    using ::winrt::Windows::Foundation::IInspectable;
    using ::winrt::Windows::Foundation::Point;
    using ::Osmium::Core::RemoteOsdPosition;

    namespace
    {
        double OsdOffset(std::optional<double> position, double range) noexcept
        {
            return (position && std::isfinite(*position) ? std::clamp(*position, 0.0, 1.0) : 1.0) * std::max(0.0, range);
        }

        double OsdFraction(double offset, double range) noexcept
        {
            return range > 0 && std::isfinite(offset) ? std::clamp(offset / range, 0.0, 1.0) : 1.0;
        }

        void SetOsdOffset(::winrt::Microsoft::UI::Xaml::Media::TranslateTransform const& transform, double x, double y)
        {
            if (transform.X() != x) transform.X(x);
            if (transform.Y() != y) transform.Y(y);
        }
    }

    ::winrt::event_token RemoteSessionWindow::OsdPositionLockRequested(
        ::winrt::Windows::Foundation::EventHandler<IInspectable> const& handler)
    {
        return m_osdPositionLockRequested.add(handler);
    }

    void RemoteSessionWindow::OsdPositionLockRequested(::winrt::event_token const& token) noexcept
    {
        m_osdPositionLockRequested.remove(token);
    }

    ::winrt::event_token RemoteSessionWindow::OsdLayoutSaved(
        ::winrt::Windows::Foundation::EventHandler<IInspectable> const& handler)
    {
        return m_osdLayoutSaved.add(handler);
    }

    void RemoteSessionWindow::OsdLayoutSaved(::winrt::event_token const& token) noexcept
    {
        m_osdLayoutSaved.remove(token);
    }

    void RemoteSessionWindow::InitializeOsdPositions()
    {
        if (!m_session) return;
        try
        {
            const ::Osmium::Core::SettingsService service(::Osmium::Core::ExecutableDirectory());
            const ::Osmium::Core::OsmiumSettings settings = service.ReadSettings();
            m_osdPositionLocked = settings.OsdPositionLocked;
            const std::wstring& device = m_session->DeviceId();
            const std::wstring id = device.starts_with(L"lan:") ? device : ::Osmium::Core::DeviceIdentity::NormalizeDeviceId(device);
            const auto found = settings.RemoteSessionOsdLayouts.find(id);
            m_osdLayout = found == settings.RemoteSessionOsdLayouts.end() ? ::Osmium::Core::RemoteOsdLayout{} : found->second;
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); }
        UpdateOsdInteraction();
        LayoutOsdPositions();
    }

    void RemoteSessionWindow::SetOsdPositionLocked(bool locked)
    {
        const bool unlocking = m_osdPositionLocked && !locked;
        m_osdPositionLocked = locked;
        if (unlocking && m_mouseCapture.Active() &&
            (PerformanceOsdBorder().Visibility() == Visibility::Visible || NetworkOsdBorder().Visibility() == Visibility::Visible))
            ReleaseMouseCapture(true);
        if (locked) FinishOsdDrag(true);
        OsdPositionLockItem().IsChecked(locked);
        OsdPositionResetItem().IsEnabled(!locked && (m_osdLayout.Performance || m_osdLayout.Network));
        UpdateOsdInteraction();
    }

    void RemoteSessionWindow::OsdPositionLock_Click(IInspectable const&, RoutedEventArgs const&)
    {
        m_osdPositionLockRequested(*this, ::winrt::box_value(OsdPositionLockItem().IsChecked()));
        OsdPositionLockItem().IsChecked(m_osdPositionLocked);
    }

    void RemoteSessionWindow::OsdPositionReset_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_osdPositionLocked) return;
        m_osdLayout = {};
        LayoutOsdPositions();
        SaveOsdLayout();
    }

    void RemoteSessionWindow::SaveOsdLayout()
    {
        if (!m_session) return;
        try
        {
            const ::Osmium::Core::SettingsService service(::Osmium::Core::ExecutableDirectory());
            service.SaveSessionOsdLayout(m_session->DeviceId(), m_osdLayout);
            m_osdLayoutSaved(*this, nullptr);
        }
        catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); }
    }

    void RemoteSessionWindow::UpdateOsdInteraction()
    {
        const bool enabled = !m_osdPositionLocked && !m_mouseCapture.Active() && m_firstFrame && !m_closed;
        if (!enabled)
        {
            m_osdHovered = nullptr;
            FinishOsdDrag(true);
        }
        if (m_osdHovered && m_osdHovered.Visibility() != Visibility::Visible) m_osdHovered = nullptr;
        if (PerformanceOsdBorder().IsHitTestVisible() != enabled) PerformanceOsdBorder().IsHitTestVisible(enabled);
        if (NetworkOsdBorder().IsHitTestVisible() != enabled) NetworkOsdBorder().IsHitTestVisible(enabled);
    }

    void RemoteSessionWindow::LayoutOsdPositions()
    {
        const double stageWidth = VideoStage().ActualWidth(), stageHeight = VideoStage().ActualHeight();
        if (stageWidth <= 0 || stageHeight <= 0) return;
        const Border performance = PerformanceOsdBorder(), network = NetworkOsdBorder();
        const Thickness pm = performance.Margin(), nm = network.Margin();
        const double pw = performance.ActualWidth(), ph = performance.ActualHeight();
        const double px = OsdOffset(m_osdLayout.Performance ? std::optional{m_osdLayout.Performance->X} : std::nullopt, stageWidth - pm.Left - pm.Right - pw);
        const double py = OsdOffset(m_osdLayout.Performance ? std::optional{m_osdLayout.Performance->Y} : std::nullopt, stageHeight - pm.Top - pm.Bottom - ph);
        SetOsdOffset(PerformanceOsdOffset(), px, py);
        if (network.Visibility() != Visibility::Visible) return;
        const double width = std::max(0.0, stageWidth - nm.Left - nm.Right);
        const double height = std::max(0.0, stageHeight - nm.Top - nm.Bottom);
        const double preferredWidth = m_networkOsdSize == ::Osmium::Core::NetworkOsdSize::Small ? 166 :
            m_networkOsdSize == ::Osmium::Core::NetworkOsdSize::Large ? 278 : 220;
        const double preferredHeight = m_networkOsdSize == ::Osmium::Core::NetworkOsdSize::Small ? 90 :
            m_networkOsdSize == ::Osmium::Core::NetworkOsdSize::Large ? 148 : 116;
        double nw = std::min(width, preferredWidth), nh = std::min(height, preferredHeight);
        double nx = 0, ny = 0;
        if (!m_osdLayout.Network && performance.Visibility() == Visibility::Visible && ph > 0 && nw > 0 && nh > 0)
        {
            constexpr double gap = 8;
            const double left = std::max(0.0, px - gap), right = std::max(0.0, width - px - pw - gap);
            const double above = std::max(0.0, py - gap), below = std::max(0.0, height - py - ph - gap);
            const double horizontal = std::max(left, right), vertical = std::max(above, below);
            if (horizontal >= nw || horizontal / nw >= vertical / nh)
            {
                nw = std::min(nw, horizontal);
                nx = left >= nw ? left - nw : px + pw + gap;
                ny = std::clamp(py + ph - nh, 0.0, std::max(0.0, height - nh));
            }
            else
            {
                nh = std::min(nh, vertical);
                ny = above >= nh ? above - nh : py + ph + gap;
                nx = std::clamp(px + pw - nw, 0.0, std::max(0.0, width - nw));
            }
        }
        else
        {
            nx = OsdOffset(m_osdLayout.Network ? std::optional{m_osdLayout.Network->X} : std::nullopt, width - nw);
            ny = OsdOffset(m_osdLayout.Network ? std::optional{m_osdLayout.Network->Y} : std::nullopt, height - nh);
        }
        if (network.Width() != nw) network.Width(nw);
        if (network.Height() != nh) network.Height(nh);
        SetOsdOffset(NetworkOsdOffset(), nx, ny);
    }

    void RemoteSessionWindow::Osd_PointerEntered(IInspectable const& sender, PointerRoutedEventArgs const&)
    {
        if (m_osdPositionLocked || m_mouseCapture.Active()) return;
        const auto captures = InputSurface().PointerCaptures();
        if (captures && captures.Size() != 0) return;
        m_osdHovered = sender.try_as<FrameworkElement>();
    }

    void RemoteSessionWindow::Osd_PointerExited(IInspectable const& sender, PointerRoutedEventArgs const&)
    {
        if (m_osdHovered && m_osdHovered == sender.try_as<FrameworkElement>()) m_osdHovered = nullptr;
    }

    void RemoteSessionWindow::Osd_PointerPressed(IInspectable const& sender, PointerRoutedEventArgs const& args)
    {
        args.Handled(true);
        if (m_osdPositionLocked || m_mouseCapture.Active() || m_osdDrag) return;
        const FrameworkElement panel = sender.try_as<FrameworkElement>();
        if (!panel || !args.GetCurrentPoint(VideoStage()).Properties().IsLeftButtonPressed()) return;
        const ::winrt::Microsoft::UI::Xaml::Input::Pointer pointer = args.Pointer();
        if (!panel.CapturePointer(pointer)) return;
        m_osdDrag = OsdDrag{panel, pointer, args.GetCurrentPoint(VideoStage()).Position(),
            args.GetCurrentPoint(panel).Position(), panel == PerformanceOsdBorder().as<FrameworkElement>(), false};
    }

    void RemoteSessionWindow::Osd_PointerMoved(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (!m_osdDrag || args.Pointer().PointerId() != m_osdDrag->PointerRef.PointerId()) return;
        args.Handled(true);
        if (m_osdPositionLocked || m_mouseCapture.Active()) { FinishOsdDrag(true); return; }
        const Point point = args.GetCurrentPoint(VideoStage()).Position();
        OsdDrag& drag = *m_osdDrag;
        if (!drag.Moved && std::abs(point.X - drag.Press.X) < 2 && std::abs(point.Y - drag.Press.Y) < 2) return;
        const Thickness margin = drag.Panel.Margin();
        const double width = VideoStage().ActualWidth() - margin.Left - margin.Right - drag.Panel.ActualWidth();
        const double height = VideoStage().ActualHeight() - margin.Top - margin.Bottom - drag.Panel.ActualHeight();
        const RemoteOsdPosition position{OsdFraction(point.X - margin.Left - drag.Grab.X, width),
            OsdFraction(point.Y - margin.Top - drag.Grab.Y, height)};
        if (drag.Performance) m_osdLayout.Performance = position;
        else m_osdLayout.Network = position;
        drag.Moved = true;
        LayoutOsdPositions();
    }

    void RemoteSessionWindow::Osd_PointerReleased(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_osdDrag && args.Pointer().PointerId() == m_osdDrag->PointerRef.PointerId())
        {
            args.Handled(true);
            FinishOsdDrag(true);
        }
    }

    void RemoteSessionWindow::Osd_PointerCanceled(IInspectable const&, PointerRoutedEventArgs const& args)
    {
        if (m_osdDrag && args.Pointer().PointerId() == m_osdDrag->PointerRef.PointerId()) FinishOsdDrag(false);
    }

    void RemoteSessionWindow::FinishOsdDrag(bool releaseCapture)
    {
        if (!m_osdDrag) return;
        const OsdDrag drag = *m_osdDrag;
        m_osdDrag.reset();
        if (releaseCapture)
        {
            try { drag.Panel.ReleasePointerCapture(drag.PointerRef); }
            catch (const ::winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        }
        if (drag.Moved) SaveOsdLayout();
    }

    void RemoteSessionWindow::Osd_SizeChanged(IInspectable const&, SizeChangedEventArgs const&)
    {
        LayoutOsdPositions();
    }
}
