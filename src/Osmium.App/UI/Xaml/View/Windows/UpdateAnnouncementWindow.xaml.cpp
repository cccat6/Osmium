#include "XamlWorkaround.h"
#include "UI/Xaml/View/Windows/UpdateAnnouncementWindow.xaml.h"
#include "Generated Files/UI/Xaml/View/Windows/UpdateAnnouncementWindow.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Windows/UpdateAnnouncementWindow.g.cpp")
#include "UI/Xaml/View/Windows/UpdateAnnouncementWindow.g.cpp"
#endif

import std;
import winrtplus.Microsoft.UI.Interop;
import winrt.Microsoft.UI.Windowing;
import winrt.Windows.Foundation;
import Osmium.Core.LocalizationService;
import Osmium.Core.WindowManagerService;
import Osmium.Core.ImmersiveWindowService;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    void UpdateAnnouncementWindow::Configure(hstring const& version, hstring const& build, hstring const& downloadUrl,
        Microsoft::UI::Xaml::ElementTheme theme)
    {
        InitializeComponent();
        m_version = version;
        m_build = build;
        RefreshLocalizedLabels();
        Root().RequestedTheme(theme);
        DownloadLink().Visibility(downloadUrl.empty() ? Microsoft::UI::Xaml::Visibility::Collapsed :
            Microsoft::UI::Xaml::Visibility::Visible);
        if (!downloadUrl.empty()) DownloadLink().NavigateUri(::winrt::Windows::Foundation::Uri(downloadUrl));
        const auto window = AppWindow();
        if (const auto presenter = window.Presenter().try_as<Microsoft::UI::Windowing::OverlappedPresenter>())
        {
            presenter.IsMaximizable(false);
            presenter.IsMinimizable(false);
            presenter.IsResizable(false);
        }
        ::Osmium::Core::ResizeWindowWithDpi(window, *this, 480, 380);
        ::Osmium::Core::CenterWindowOnScreen(window, 480, 380);
        ::Osmium::Core::ApplyImmersiveWindowFrame(Microsoft::UI::GetWindowFromWindowId(window.Id()),
            theme == Microsoft::UI::Xaml::ElementTheme::Dark);
    }

    void UpdateAnnouncementWindow::RefreshLocalizedLabels()
    {
        using ::Osmium::Core::LocalizationService;
        const std::array arguments{std::wstring(m_version)};
        Title(LocalizationService::GetString(L"Update_WindowTitle"));
        Heading().Text(LocalizationService::Format(L"Update_TitleFmt", arguments));
        const std::array buildArguments{std::wstring(m_build)};
        Notes().Text(m_build.empty() ? hstring(LocalizationService::GetString(L"Update_NoNotes")) :
            hstring(LocalizationService::Format(L"Update_BuildFmt", buildArguments)));
    }

    void UpdateAnnouncementWindow::Close_Click(::winrt::Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&)
    {
        Close();
    }
}
