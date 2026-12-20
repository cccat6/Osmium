#include "XamlWorkaround.h"
#include "UI/Xaml/Control/ManagedAccountDevicesPane.xaml.h"
#include "UI/Xaml/Control/ManagedAccountDevicesPane.xaml.g.hpp"
#if __has_include("UI/Xaml/Control/ManagedAccountDevicesPane.g.cpp")
#include "UI/Xaml/Control/ManagedAccountDevicesPane.g.cpp"
#endif

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Controls;
    using ::winrt::Windows::Foundation::IInspectable;

    ManagedAccountDevicesPane::ManagedAccountDevicesPane() { InitializeComponent(); }

    DependencyProperty ManagedAccountDevicesPane::ViewModelProperty()
    {
        static const DependencyProperty property = DependencyProperty::Register(L"ViewModel",
            xaml_typename<::winrt::Osmium::ViewModels::AccountViewModel>(), xaml_typename<class_type>(), nullptr);
        return property;
    }

    ::winrt::Osmium::ViewModels::AccountViewModel ManagedAccountDevicesPane::ViewModel() const
    {
        return GetValue(ViewModelProperty()).try_as<::winrt::Osmium::ViewModels::AccountViewModel>();
    }

    void ManagedAccountDevicesPane::ViewModel(::winrt::Osmium::ViewModels::AccountViewModel const& value) { SetValue(ViewModelProperty(), value); }

    DependencyProperty ManagedAccountDevicesPane::SettingsProperty()
    {
        static const DependencyProperty property = DependencyProperty::Register(L"Settings",
            xaml_typename<::winrt::Osmium::ViewModels::SettingsViewModel>(), xaml_typename<class_type>(), nullptr);
        return property;
    }

    ::winrt::Osmium::ViewModels::SettingsViewModel ManagedAccountDevicesPane::Settings() const
    {
        return GetValue(SettingsProperty()).try_as<::winrt::Osmium::ViewModels::SettingsViewModel>();
    }

    void ManagedAccountDevicesPane::Settings(::winrt::Osmium::ViewModels::SettingsViewModel const& value) { SetValue(SettingsProperty(), value); }
    Visibility ManagedAccountDevicesPane::AccountVisibility(bool value) const noexcept { return value ? Visibility::Visible : Visibility::Collapsed; }
    Visibility ManagedAccountDevicesPane::SignedOutVisibility(bool value) const noexcept { return value ? Visibility::Collapsed : Visibility::Visible; }

    void ManagedAccountDevicesPane::ManagedDeviceAction_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        const Button button = sender.try_as<Button>();
        const auto account = ViewModel();
        const auto device = button ? button.DataContext().try_as<::winrt::Osmium::ViewModels::RemoteDeviceEntry>() : nullptr;
        if (account && device && button.Tag()) account.RequestManagedDeviceAction(unbox_value<hstring>(button.Tag()), device);
    }

    void ManagedAccountDevicesPane::ManagedDevicePageAction_Click(IInspectable const& sender, RoutedEventArgs const&)
    {
        const Button button = sender.try_as<Button>();
        const auto account = ViewModel();
        if (!button || !button.Tag() || !account) return;
        const hstring action = unbox_value<hstring>(button.Tag());
        if (action == L"Refresh") account.RequestRefreshManagedDevices();
        else if (action == L"Previous") account.RequestPreviousManagedDevicePage();
        else if (action == L"Next") account.RequestNextManagedDevicePage();
    }

    void ManagedAccountDevicesPane::DeviceSidebar_Toggled(IInspectable const& sender, RoutedEventArgs const&)
    {
        const ToggleSwitch toggle = sender.try_as<ToggleSwitch>();
        const auto device = toggle ? toggle.DataContext().try_as<::winrt::Osmium::ViewModels::RemoteDeviceEntry>() : nullptr;
        const auto settings = Settings();
        if (!settings || !device || toggle.IsOn() == device.SidebarVisible()) return;
        settings.RequestDeviceSidebarVisibility(device, toggle.IsOn());
        if (toggle.IsOn() != device.SidebarVisible()) toggle.IsOn(device.SidebarVisible());
    }
}
