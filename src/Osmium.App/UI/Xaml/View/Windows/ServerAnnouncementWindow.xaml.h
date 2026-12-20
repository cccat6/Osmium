#pragma once

import std;
import winrt.Windows.Foundation;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;

#include "UI/Xaml/View/Windows/ServerAnnouncementWindow.g.h"

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    struct ServerAnnouncementWindow : ServerAnnouncementWindowT<ServerAnnouncementWindow>
    {
        void Configure(hstring const& title, hstring const& message, bool important, int32_t closeDelaySeconds, ::winrt::Microsoft::UI::Xaml::ElementTheme theme);
        bool CompletedByUser() const noexcept;
        void ForceClose();
        void RefreshLocalizedLabels();
        void CloseButton_Click(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        int RemainingSeconds() const noexcept;
        void UpdateCountdown();
        void StopCountdown() noexcept;

        std::chrono::steady_clock::time_point m_deadline{};
        ::winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{nullptr};
        ::winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer::Tick_revoker m_timerTick;
        bool m_important{};
        bool m_hadCountdown{};
        bool m_completedByUser{};
        bool m_forceClosing{};
    };
}

namespace winrt::Osmium::UI::Xaml::View::Windows::factory_implementation
{
    struct ServerAnnouncementWindow : ServerAnnouncementWindowT<ServerAnnouncementWindow, implementation::ServerAnnouncementWindow> {};
}
