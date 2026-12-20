module;

#include "XamlWorkaround.h"

module Osmium.App;

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Osmium.ViewModels;
import Osmium.Core.AccountService;
import Osmium.Core.DeviceAnnotations;
import Osmium.Core.LocalizationService;
import Osmium.Core.LoggingService;

namespace winrt::Osmium::implementation
{
    winrt::fire_and_forget App::EditDeviceAnnotations(std::wstring deviceId)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        if (m_exiting || m_peerManagementBusy || !m_account || !m_account->IsLoggedIn() || m_account->IsLocked() || !m_window)
            co_return;

        const std::wstring userId = m_account->UserId();
        std::wstring note;
        std::wstring tagColor;
        {
            const std::vector<::Osmium::Core::AccountDevice> devices = m_account->Devices();
            const auto device = std::ranges::find_if(devices, [&](const ::Osmium::Core::AccountDevice& entry)
            {
                return entry.deviceId == deviceId;
            });
            if (device == devices.end()) co_return;
            note = device->note;
            tagColor = device->tagColor;
        }

        using namespace Microsoft::UI::Xaml;
        using namespace Microsoft::UI::Xaml::Controls;
        const FrameworkElement content = m_window.Content().try_as<FrameworkElement>();
        if (!content || !content.XamlRoot()) co_return;
        m_peerManagementBusy = true;
        try
        {
            RefreshPeerActions();
            const ::winrt::Osmium::ViewModels::DeviceAnnotationDialogViewModel viewModel{hstring{note}, hstring{tagColor}};
            ContentDialog dialog;
            dialog.XamlRoot(content.XamlRoot());
            dialog.RequestedTheme(content.ActualTheme());
            dialog.Title(box_value(hstring{::Osmium::Core::LocalizationService::GetString(L"DeviceAnnotation_Edit")}));
            dialog.PrimaryButtonText(hstring{::Osmium::Core::LocalizationService::GetString(L"Acc_SaveBtn")});
            dialog.CloseButtonText(hstring{::Osmium::Core::LocalizationService::GetString(L"Dialog_Cancel")});
            dialog.DefaultButton(ContentDialogButton::Primary);
            dialog.Content(viewModel);
            dialog.ContentTemplate(Application::Current().Resources().Lookup(box_value(L"DeviceAnnotationDialogContentTemplate")).as<DataTemplate>());
            dialog.PrimaryButtonClick([weak = get_weak(), deviceId, userId, viewModel]
                (ContentDialog const&, ContentDialogButtonClickEventArgs const& args)
            {
                if (const auto app = weak.get()) app->SubmitDeviceAnnotations(deviceId, userId, args, viewModel);
                else args.Cancel(true);
            });
            const ContentDialogResult result = co_await dialog.ShowAsync();
            if (result == ContentDialogResult::Primary && !m_exiting && m_account->UserId() == userId)
                RefreshAccountDevices();
        }
        catch (const ::winrt::hresult_error& error)
        {
            if (m_logging) m_logging->Warn("Could not show device annotations: " + ::winrt::to_string(error.message()));
        }
        catch (const std::exception& error)
        {
            if (m_logging) m_logging->Warn(error.what());
        }
        m_peerManagementBusy = false;
        if (!m_exiting) RefreshPeerActions();
    }

    winrt::fire_and_forget App::SubmitDeviceAnnotations(std::wstring deviceId, std::wstring userId,
        Microsoft::UI::Xaml::Controls::ContentDialogButtonClickEventArgs args,
        ::winrt::Osmium::ViewModels::DeviceAnnotationDialogViewModel viewModel)
    {
        [[maybe_unused]] const ::winrt::com_ptr<App> lifetime = get_strong();
        const Microsoft::UI::Xaml::Controls::ContentDialogButtonClickDeferral deferral = args.GetDeferral();
        args.Cancel(true);
        const ::winrt::apartment_context uiThread;
        bool ok = false;
        int code = ::Osmium::Core::OsmiumErrorCode::AccountAuthRequired;
        const std::optional<std::wstring> note = ::Osmium::Core::NormalizeDeviceNote(std::wstring_view(viewModel.Note()));
        const std::wstring color(viewModel.ColorKey());
        if (!note)
        {
            const std::array arguments{std::to_wstring(::Osmium::Core::DeviceNoteLimit)};
            viewModel.ErrorText(hstring{::Osmium::Core::LocalizationService::Format(L"DeviceAnnotation_NoteLimit", arguments)});
            deferral.Complete();
            co_return;
        }
        if (!m_exiting && m_account && m_account->IsLoggedIn() && !m_account->IsLocked() && m_account->UserId() == userId)
        {
            co_await ::winrt::resume_background();
            try
            {
                const WorkerApartment apartment;
                const ::Osmium::Core::AccountApiResult result = m_account->UpdateDeviceAnnotations(deviceId, *note, color, userId);
                ok = result.ok;
                code = result.code;
            }
            catch (const ::winrt::hresult_error&)
            {
                code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
            }
            catch (const std::exception&)
            {
                code = ::Osmium::Core::OsmiumErrorCode::NetworkError;
            }
            co_await uiThread;
        }
        ok = ok && !m_exiting && m_account && !m_account->IsLocked() && m_account->UserId() == userId;
        if (!ok)
            viewModel.ErrorText(AccountError(code == 0 ? ::Osmium::Core::OsmiumErrorCode::AccountAuthRequired : code,
                ::Osmium::Core::LocalizationService::GetString(L"DeviceAnnotation_Edit") + L": "));
        args.Cancel(!ok);
        deferral.Complete();
    }
}
