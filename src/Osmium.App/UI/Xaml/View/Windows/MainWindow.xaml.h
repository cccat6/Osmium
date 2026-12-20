#pragma once

import std;
import Osmium.Core.LanRemoteService;
import Osmium.Helpers.WindowExBase;
import winrt_base;
import winrt.Microsoft.UI.Dispatching;
import winrt.Windows.Foundation;
import winrt.Windows.Foundation.Collections;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Xaml.Media.Animation;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Osmium.ViewModels;
import winrt.Osmium.UI.Xaml.View.Pages;
#include "UI/Xaml/View/Windows/MainWindow.g.h"

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    struct MainWindow : MainWindowT<MainWindow>, WindowExBase<MainWindow>
    {
        void InitializeComponent();
        hstring SelectedSection() const
        {
            return m_selectedSection;
        }
        ::winrt::Microsoft::UI::Xaml::Visibility SectionVisibility(hstring const& section, hstring const& selectedSection) const noexcept;
        void NavigateTo(hstring const& section);
        void NavigateToSettings(hstring const& initialTab);
        void NavigateToAccount(hstring const& initialTab);
        void SetBackground(::winrt::Microsoft::UI::Xaml::Media::ImageSource const& image, double brightness);
        void RefreshAccent();
        void SetLanRemoteService(std::shared_ptr<::Osmium::Core::LanRemoteService> service);
        void LanClientWindowOpened(std::wstring_view deviceId);
        void ApplySidebarVisibility(bool showLocalDevice, ::winrt::Windows::Foundation::Collections::IVectorView<hstring> const& visibleDeviceIds);
        void UpdatePeerNavigation(::winrt::Windows::Foundation::Collections::IVectorView<::winrt::Osmium::ViewModels::RemoteDeviceEntry> const& devices, hstring const& localDeviceId, bool canAnnotate);
        void UpdateLocalPresence(bool online, bool controlled, bool refresh);
        void RefreshLanLocalization();
        hstring SelectedPeerDeviceId() const
        {
            return m_selectedPeerDeviceId;
        }
        ::winrt::Osmium::UI::Xaml::View::Pages::PeerDevicePage PeerDetails();
        event_token PeerDeviceSelected(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void PeerDeviceSelected(event_token const& token) noexcept;
        event_token DeviceAnnotationRequested(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void DeviceAnnotationRequested(event_token const& token) noexcept;
        ::winrt::Windows::Foundation::IAsyncOperation<bool> ConfirmRemoteSessionAsync(hstring const& message);
        ::winrt::Windows::Foundation::IAsyncOperation<bool> ConfirmLocalQuickLaunchAsync(hstring const& appName, hstring const& message);
        ::winrt::Windows::Foundation::IAsyncOperation<bool> ConfirmLanPairingAsync(hstring const& message);
        ::winrt::Windows::Foundation::IAsyncOperation<bool> ConfirmLanPairingAsync(hstring const& message, std::stop_token cancellation, std::chrono::steady_clock::time_point deadline);
        ::winrt::Windows::Foundation::IAsyncOperation<bool> ConfirmLanAccessAsync(hstring const& message, std::stop_token cancellation, std::chrono::steady_clock::time_point deadline);
        ::winrt::Windows::Foundation::IAsyncOperation<bool> ConfirmPortMappingAsync(hstring const& message);
        ::winrt::Windows::Foundation::IAsyncOperation<bool> ConfirmDriverActionAsync(hstring const& title, hstring const& message, std::stop_token cancellation, std::chrono::steady_clock::time_point deadline);
        ::winrt::Windows::Foundation::IAsyncAction ShowErrorAsync(hstring const& message);
        void ApplyTheme(::winrt::Microsoft::UI::Xaml::ElementTheme theme);
        void EnterHostRemoteLock(std::wstring sessionId, std::wstring controllerName, bool viewOnly, std::chrono::steady_clock::time_point startedAt);
        void ExitHostRemoteLock() noexcept;
        void InitializeChrome();
        void StartLaunchAnimation();
        void DismissLaunchAnimation() noexcept;
        void Root_PointerPressed(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        event_token UserInteraction(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void UserInteraction(event_token const& token) noexcept;
        ::winrt::Osmium::ViewModels::RemoteHomeViewModel OverviewViewModel();
        ::winrt::Osmium::ViewModels::RemoteConnectViewModel RemoteConnectViewModel();
        ::winrt::Osmium::ViewModels::QuickLaunchViewModel QuickLaunchViewModel();
        ::winrt::Osmium::ViewModels::MessageCenterViewModel MessageCenterViewModel();
        ::winrt::Osmium::ViewModels::AccountViewModel AccountViewModel();
        ::winrt::Osmium::ViewModels::SettingsViewModel SettingsViewModel();
        ::winrt::Osmium::ViewModels::FileTransferViewModel FileTransferViewModel();
        ::winrt::Osmium::ViewModels::TouchLayoutsViewModel TouchLayoutsViewModel();
        ::winrt::Windows::Foundation::IAsyncOperation<hstring> ShowTouchLayoutsDialog();
        bool DeferTouchLayoutsAction(hstring const& action);
        ::winrt::Osmium::ViewModels::PortMappingViewModel PortMappingViewModel();
        void SidebarContentViewport_SizeChanged(::winrt::Windows::Foundation::IInspectable const& sender,
            ::winrt::Microsoft::UI::Xaml::SizeChangedEventArgs const& args);
        void Navigation_SelectionChanged(::winrt::Microsoft::UI::Xaml::Controls::NavigationView const&, ::winrt::Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const&);
        void HostLockDisconnect_Click(::winrt::Windows::Foundation::IInspectable const&, ::winrt::Microsoft::UI::Xaml::RoutedEventArgs const&);
        event_token HostLockDisconnectRequested(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void HostLockDisconnectRequested(event_token const& token) noexcept;
        event_token PropertyChanged(::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(event_token const& token) noexcept;
        event_token GamepadSettingsChanged(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void GamepadSettingsChanged(event_token const& token) noexcept;
        event_token SettingsOpened(::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable> const& handler);
        void SettingsOpened(event_token const& token) noexcept;

    private:
        ::winrt::Windows::Foundation::IAsyncOperation<::winrt::Microsoft::UI::Xaml::Controls::ContentDialog> PrepareDialogAsync(hstring key, hstring message);
        void UpdateChrome();
        double BackgroundOpacity();
        void StopBackgroundTransition() noexcept;
        void UpdateBackgroundOpacity();
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_backgroundFade{nullptr};
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Timeline::Completed_revoker m_backgroundFadeCompleted;
        void ApplySelection(hstring const& tag);
        int SidebarItemIndex(hstring const& tag);
        void AnimateSidebarSelection(hstring const& previous, hstring const& current);
        ::winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard m_sidebarAnimation{nullptr};
        void SetAnnotationMenu(::winrt::Microsoft::UI::Xaml::Controls::NavigationViewItem const& item, hstring const& deviceId, bool enabled);
        void UpdateHostLockDisplay();
        bool m_chromeInitialized{};
        double m_backgroundBrightness{0.5};
        ::winrt::event<::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable>> m_userInteraction;
        hstring m_selectedSection{ L"Overview" };
        hstring m_pendingAccountTab;
        hstring m_selectedPeerDeviceId;
        std::map<hstring, ::winrt::Microsoft::UI::Xaml::Controls::NavigationViewItem> m_peerItems;
        hstring m_localTagColor;
        hstring m_localAnnotationId;
        ::winrt::event<::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable>> m_peerDeviceSelected;
        ::winrt::event<::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable>> m_deviceAnnotationRequested;
        bool m_initialized{};
        ::winrt::Microsoft::UI::Xaml::Controls::ContentDialog m_touchLayoutsDialog{nullptr};
        hstring m_touchLayoutsPendingAction;
        ::winrt::Osmium::UI::Xaml::View::Pages::GamepadMapperPage m_gamepadPage{ nullptr };
        std::wstring m_hostLockSessionId, m_hostLockControllerName;
        std::chrono::steady_clock::time_point m_hostLockStartedAt{};
        bool m_hostWindowLocked{}, m_hostLockDisconnecting{}, m_hostLockViewOnly{};
        ::winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_hostLockTimer{ nullptr };
        ::winrt::event<::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable>> m_hostLockDisconnectRequested;
        ::winrt::event<::winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
        ::winrt::event<::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable>> m_gamepadSettingsChanged;
        ::winrt::event<::winrt::Windows::Foundation::EventHandler<::winrt::Windows::Foundation::IInspectable>> m_settingsOpened;
    };
}

namespace winrt::Osmium::UI::Xaml::View::Windows::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
