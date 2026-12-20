#include "XamlWorkaround.h"
#include "UI/Xaml/Control/MessageDocumentContent.xaml.h"
#include "UI/Xaml/View/Windows/MessagePreviewWindow.xaml.h"
#include "UI/Xaml/View/Windows/MessagePreviewWindow.xaml.g.hpp"
#if __has_include("UI/Xaml/View/Windows/MessagePreviewWindow.g.cpp")
#include "UI/Xaml/View/Windows/MessagePreviewWindow.g.cpp"
#endif

import winrt.Microsoft.UI.Xaml.Media;
import winrt.Microsoft.UI.Windowing;
import winrtplus.Microsoft.UI.Interop;
import Osmium.Core.ImmersiveWindowService;
import Osmium.Core.LocalizationService;
import Osmium.Core.WindowManagerService;

namespace winrt::Osmium::UI::Xaml::View::Windows::implementation
{
    using namespace Microsoft::UI::Xaml;
    using namespace Microsoft::UI::Xaml::Media;

    MessagePreviewWindow::MessagePreviewWindow()
    {
        InitializeComponent();
        if (Microsoft::UI::Windowing::AppWindowTitleBar::IsCustomizationSupported())
        {
            ExtendsContentIntoTitleBar(true);
            SetTitleBar(TitleBar());
        }
        else TitleBar().Visibility(Visibility::Collapsed);
        try { SystemBackdrop(MicaBackdrop{}); }
        catch (const ::winrt::hresult_error&)
        {
            Root().Background(Application::Current().Resources().Lookup(box_value(L"ApplicationPageBackgroundThemeBrush")).as<Brush>());
        }
        Root().ActualThemeChanged([weak = get_weak()](auto const&, auto const&)
        {
            if (const auto self = weak.get())
            {
                const Microsoft::UI::Windowing::AppWindow window = self->AppWindow();
                ::Osmium::Core::ApplyImmersiveWindowFrame(Microsoft::UI::GetWindowFromWindowId(window.Id()),
                    self->Root().ActualTheme() == ElementTheme::Dark);
            }
        });
    }

    void MessagePreviewWindow::Configure(hstring const& title, hstring const& publishedText, ElementTheme theme)
    {
        Title(title);
        Root().RequestedTheme(theme);
        Heading().Text(title);
        Published().Text(publishedText);
        const Microsoft::UI::Windowing::AppWindow window = AppWindow();
        ::Osmium::Core::ResizeWindowWithDpi(window, *this, 857, 681);
        ::Osmium::Core::CenterWindowOnScreen(window, 857, 681);
        ::Osmium::Core::ApplyImmersiveWindowFrame(Microsoft::UI::GetWindowFromWindowId(window.Id()), theme == ElementTheme::Dark);
        RefreshLocalizedLabels();
    }

    void MessagePreviewWindow::SetMessageText(hstring const& title, hstring const& preview, bool rejected)
    {
        Title(title);
        Heading().Text(title);
        if (rejected && !m_failed) Failure().Text(preview);
    }

    void MessagePreviewWindow::SetPublishedText(hstring const& value)
    {
        Published().Text(value);
    }

    void MessagePreviewWindow::ShowFailure()
    {
        m_failed = true;
        m_hasDocument = false;
        DocumentContent().Visibility(Visibility::Collapsed);
        RefreshLocalizedLabels();
        Loading().IsActive(false);
        Loading().Visibility(Visibility::Collapsed);
        Failure().Visibility(Visibility::Visible);
    }

    void MessagePreviewWindow::RefreshLocalizedLabels()
    {
        if (m_failed) Failure().Text(hstring{::Osmium::Core::LocalizationService::GetString(L"MessageCenter_Failed")});
        if (m_hasDocument)
            ::winrt::get_self<::winrt::Osmium::UI::Xaml::Control::implementation::MessageDocumentContent>(DocumentContent())
                ->RefreshLocalizedLabels();
    }

    std::vector<::Osmium::UI::Xaml::Services::MessageImage> MessagePreviewWindow::SetDocument(
        ::Osmium::Core::CenterDocument const& document, hstring const& preview, std::stop_token cancellation)
    {
        if (document.kind == L"avatar_rejected" || document.kind == L"layout_icon_rejected")
        {
            m_failed = false;
            m_hasDocument = false;
            DocumentContent().Visibility(Visibility::Collapsed);
            Loading().IsActive(false);
            Loading().Visibility(Visibility::Collapsed);
            Failure().Text(preview);
            Failure().Visibility(Visibility::Visible);
            return {};
        }
        std::vector<::Osmium::UI::Xaml::Services::MessageImage> images =
            ::winrt::get_self<::winrt::Osmium::UI::Xaml::Control::implementation::MessageDocumentContent>(DocumentContent())
                ->SetDocument(document, preview, cancellation);
        m_hasDocument = true;
        m_failed = false;
        Loading().IsActive(false);
        Loading().Visibility(Visibility::Collapsed);
        Failure().Visibility(Visibility::Collapsed);
        DocumentContent().Visibility(Visibility::Visible);
        return images;
    }
}
