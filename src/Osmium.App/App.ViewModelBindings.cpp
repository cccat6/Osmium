module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Osmium.ViewModels;

namespace winrt::Osmium::implementation
{
    void App::BindViewModels()
    {
        m_uiDispatcher = m_window.DispatcherQueue();
        m_window.Activated([weak = get_weak()](const ::winrt::Windows::Foundation::IInspectable&,
            const ::winrt::Microsoft::UI::Xaml::WindowActivatedEventArgs& args)
        {
            if (args.WindowActivationState() == ::winrt::Microsoft::UI::Xaml::WindowActivationState::Deactivated) return;
            if (const ::winrt::com_ptr<App> app = weak.get(); app && !app->m_errorDialogMessages.empty())
                app->ShowPendingErrorDialogs();
        });
        BindHostSessionUi();


        m_overviewViewModel = m_window.OverviewViewModel();
        m_overviewViewModel.ActionRequested([weak = get_weak()](auto const&, auto const& args)
                                            {
                                                if (auto self = weak.get())
                                                {
                                                    const auto action = winrt::unbox_value<winrt::hstring>(args);
                                                    if (action == L"Save") self->SaveDeviceName(self->m_overviewViewModel.DeviceNameDraft());
                                                    else if (action == L"CopyId") self->CopyDeviceId();
                                                    else if (action == L"Refresh") self->Refresh();
                                                    else self->HandleLocalDeviceAction(action);
                                                }
                                            });
        m_accountViewModel = m_window.AccountViewModel();
        m_accountViewModel.ActionRequested([weak = get_weak()](auto const&, auto const& args)
                                           {
                                               if (auto self = weak.get()) self->HandleAccountAction(winrt::unbox_value<winrt::hstring>(args));
                                           });
        m_accountViewModel.ManagedDevicePageRequested([weak = get_weak()](auto const&, std::int32_t offset)
                                                       {
                                                           if (auto self = weak.get()) self->RefreshManagedDevicePage(offset);
                                                       });
        m_accountViewModel.ManagedDeviceActionRequested([weak = get_weak()](auto const& device, winrt::hstring const& action)
                                                         {
                                                             if (auto self = weak.get()) self->HandleManagedDeviceAction(device, action);
                                                         });
        m_settingsViewModel = m_window.SettingsViewModel();
        m_settingsViewModel.DeviceSidebarVisibilityRequested([weak = get_weak()]
            (const ::winrt::Osmium::ViewModels::RemoteDeviceEntry& device, bool visible)
        {
            if (const ::winrt::com_ptr<App> app = weak.get()) app->SetDeviceSidebarVisibility(device, visible);
        });
        m_settingsViewModel.ActionRequested([weak = get_weak()](auto const&, auto const& args)
                                            {
                                                if (auto self = weak.get()) self->HandleSettingsAction(winrt::unbox_value<winrt::hstring>(args));
                                            });
        m_settingsViewModel.PropertyChanged([weak = get_weak()](auto const&, winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
                                            {
                                                if (const auto self = weak.get()) self->HandleSettingsPropertyChanged(args.PropertyName());
                                            });
        m_fileTransferViewModel = m_window.FileTransferViewModel();
        m_fileTransferViewModel.ActionRequested([weak = get_weak()](auto const&, auto const& args)
                                                {
                                                    if (auto self = weak.get()) self->HandleFileTransferAction(winrt::unbox_value<winrt::hstring>(args));
                                                });
        m_fileTransferViewModel.PropertyChanged([weak = get_weak()](auto const&, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
                                                {
                                                    if (args.PropertyName() == L"ParallelismIndex")
                                                        if (auto self = weak.get()) self->SaveFileTransferParallelism();
                                                });
        m_touchLayoutsViewModel = m_window.TouchLayoutsViewModel();
        m_touchLayoutsViewModel.PropertyChanged([weak = get_weak()](auto const&, winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
                                                {
                                                    if (args.PropertyName() == L"TouchLayoutModeIndex")
                                                    {
                                                        if (const auto self = weak.get())
                                                        {
                                                            self->LoadTouchLayouts(true);
                                                            if (self->m_touchLayoutsViewModel.TouchLayoutModeIndex() == 2)
                                                                self->LoadTouchLayoutGames(0);
                                                        }
                                                    }
                                                });
        m_touchLayoutsViewModel.ActionRequested([weak = get_weak()](auto const&, auto const& args)
                                                {
                                                    if (auto self = weak.get()) self->HandleTouchLayoutsAction(winrt::unbox_value<winrt::hstring>(args));
                                                });
        m_portMappingViewModel = m_window.PortMappingViewModel();
        m_remoteConnectViewModel = m_window.RemoteConnectViewModel();
        m_remoteConnectViewModel.LocalDevice(m_overviewViewModel);
        m_window.PeerDeviceSelected([weak = get_weak()](auto const&, auto const&)
                                    {
                                        if (auto self = weak.get()) self->RefreshPeerDetails();
                                    });
        m_window.DeviceAnnotationRequested([weak = get_weak()](auto const&, auto const& args)
        {
            if (auto self = weak.get()) self->EditDeviceAnnotations(std::wstring(winrt::unbox_value<hstring>(args)));
        });
        m_window.PeerDetails().ActionRequested([weak = get_weak()](auto const&, auto const& args)
                                               {
                                                   if (auto self = weak.get()) self->HandlePeerAction(winrt::unbox_value<hstring>(args));
                                               });
        m_quickLaunchViewModel = m_window.QuickLaunchViewModel();
        m_messageCenterViewModel = m_window.MessageCenterViewModel();
        m_messageCenterViewModel.ActionRequested([weak = get_weak()](auto const&, auto const& args)
        {
            if (auto self = weak.get()) self->HandleMessageCenterAction(winrt::unbox_value<winrt::hstring>(args));
        });
        m_quickLaunchViewModel.PropertyChanged([weak = get_weak()](auto const&, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs const& args)
                                               {
                                                   if (args.PropertyName() == L"AllowLocalQuickLaunch")
                                                       if (auto self = weak.get()) self->SaveQuickLaunchHostPolicy();
                                               });
        m_quickLaunchViewModel.ActionRequested([weak = get_weak()](auto const&, auto const& args)
                                               {
                                                   if (auto self = weak.get()) self->HandleQuickLaunchAction(winrt::unbox_value<winrt::hstring>(args));
                                               });

        InitializeSystemAppearance();

    }
}
