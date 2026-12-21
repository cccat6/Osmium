module;

#include "XamlWorkaround.h"

module Osmium.App;

import winrt.Microsoft.UI.Xaml.Media.Imaging;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Data;
import winrt.Windows.UI.ViewManagement;
import winrt.Windows.Storage.Streams;
import winrt.Microsoft.Windows.Storage.Pickers;
import winrt.Windows.Foundation;
import winrt.Osmium.ViewModels;
import winrt.Osmium.UI.Xaml.View.Windows;
import Osmium.Core.WindowBackground;
import Osmium.Core.SettingsService;
import Osmium.Core.Engine;
import Osmium.Core.LocalizationService;
import Osmium.Core.LoggingService;
import Osmium.UI.Xaml.Services.AccentResources;

namespace winrt::Osmium::implementation
{
    using ::Osmium::Core::LocalizationService;

    void App::UpdateWindowBackgroundPresentation(::winrt::Osmium::ViewModels::WindowBackgroundState state)
    {
        m_settingsViewModel.SetWindowBackgroundState(state, m_windowBackgroundAccent.has_value(),
            m_settingsModel.ThemeAccentArgb.has_value());
    }

    void App::ApplyWindowAccent()
    {
        try
        {
            const std::optional<std::uint32_t> selected = m_settingsModel.UseBackgroundAccent && m_windowBackgroundAccent
                ? m_windowBackgroundAccent : m_settingsModel.ThemeAccentArgb;
            const std::uint32_t pickerColor = selected ? *selected : ::Osmium::UI::Xaml::Services::AccentArgb(
                winrt::Windows::UI::ViewManagement::UISettings().GetColorValue(winrt::Windows::UI::ViewManagement::UIColorType::Accent));
            m_settingsViewModel.WindowAccentArgb(pickerColor);
            if (selected == m_appliedAccent) return;
            const winrt::Microsoft::UI::Xaml::ResourceDictionary replacement = selected
                ? ::Osmium::UI::Xaml::Services::CreateAccentResources(*selected) : nullptr;
            const auto dictionaries = winrt::Microsoft::UI::Xaml::Application::Current().Resources().MergedDictionaries();
            std::uint32_t index{};
            if (m_accentResources && dictionaries.IndexOf(m_accentResources, index)) dictionaries.RemoveAt(index);
            if (replacement) dictionaries.Append(replacement);
            m_accentResources = replacement;
            m_appliedAccent = selected;
            if (m_window) m_window.RefreshAccent();
        }
        catch (winrt::hresult_error const& error)
        {
            OutputDebugStringW(error.message().c_str());
            if (m_logging) m_logging->Warn("Could not refresh the window accent: " + winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            OutputDebugStringA(error.what());
            if (m_logging) m_logging->Warn(error.what());
        }
    }

    void App::SaveWindowAccent(bool useBackground, std::optional<std::uint32_t> manual)
    {
        try
        {
            const ::Osmium::Core::SettingsService service(::Osmium::Core::ExecutableDirectory());
            ::Osmium::Core::OsmiumSettings settings = service.ReadSettings();
            settings.UseBackgroundAccent = useBackground;
            settings.ThemeAccentArgb = manual;
            service.SaveSettings(settings);
            m_settingsModel.UseBackgroundAccent = useBackground;
            m_settingsModel.ThemeAccentArgb = manual;
            m_settingsViewModel.UseBackgroundAccent(useBackground);
            UpdateWindowBackgroundPresentation(m_settingsViewModel.BackgroundState());
            ApplyWindowAccent();
        }
        catch (winrt::hresult_error const& error)
        {
            m_settingsViewModel.UseBackgroundAccent(m_settingsModel.UseBackgroundAccent);
            ApplyWindowAccent();
            ShowErrorDialog(error.message());
        }
        catch (std::exception const& error)
        {
            m_settingsViewModel.UseBackgroundAccent(m_settingsModel.UseBackgroundAccent);
            ApplyWindowAccent();
            ShowErrorDialog(winrt::to_hstring(error.what()));
        }
    }

    void App::SaveBackgroundAccentPreference()
    {
        if (!m_appearancePreferencesInitialized || m_exiting ||
            m_settingsModel.UseBackgroundAccent == m_settingsViewModel.UseBackgroundAccent()) return;
        SaveWindowAccent(m_settingsViewModel.UseBackgroundAccent(), m_settingsModel.ThemeAccentArgb);
    }

    void App::SaveManualWindowAccent()
    {
        if (m_exiting) return;
        const bool hasCopy = m_settingsViewModel.BackgroundState() != ::winrt::Osmium::ViewModels::WindowBackgroundState::Missing;
        SaveWindowAccent(hasCopy ? false : m_settingsModel.UseBackgroundAccent, m_settingsViewModel.WindowAccentArgb());
    }

    void App::ResetWindowAccent()
    {
        if (m_exiting) return;
        const bool hasCopy = m_settingsViewModel.BackgroundState() != ::winrt::Osmium::ViewModels::WindowBackgroundState::Missing;
        SaveWindowAccent(hasCopy ? false : m_settingsModel.UseBackgroundAccent, std::nullopt);
    }

    winrt::Windows::Foundation::IAsyncAction App::DisplayWindowBackground(::Osmium::Core::WindowBackground background,
        std::uint64_t revision)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_window || revision != m_backgroundRevision) co_return;
        if (background.png.empty())
        {
            m_windowBackgroundAccent.reset();
            UpdateWindowBackgroundPresentation(::winrt::Osmium::ViewModels::WindowBackgroundState::Missing);
            ApplyWindowAccent();
            m_window.SetBackground(nullptr, 0.5);
            co_return;
        }
        try
        {
            winrt::Windows::Storage::Streams::InMemoryRandomAccessStream stream;
            winrt::Windows::Storage::Streams::DataWriter writer(stream.GetOutputStreamAt(0));
            writer.WriteBytes(background.png);
            co_await writer.StoreAsync();
            writer.DetachStream();
            co_await stream.FlushAsync();
            stream.Seek(0);
            winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage image;
            co_await image.SetSourceAsync(stream);
            if (m_exiting || !m_window || revision != m_backgroundRevision) co_return;
            m_windowBackgroundAccent = background.accent;
            UpdateWindowBackgroundPresentation(::winrt::Osmium::ViewModels::WindowBackgroundState::Ready);
            ApplyWindowAccent();
            // Applying the accent can refresh the window theme and stop an in-flight transition.
            m_window.SetBackground(image, background.brightness);
        }
        catch (...)
        {
            if (!m_exiting && m_window && revision == m_backgroundRevision)
            {
                m_windowBackgroundAccent.reset();
                m_window.SetBackground(nullptr, 0.5);
                UpdateWindowBackgroundPresentation(::winrt::Osmium::ViewModels::WindowBackgroundState::Unreadable);
                ApplyWindowAccent();
            }
            throw;
        }
    }

    winrt::fire_and_forget App::RestoreWindowBackground()
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_window) co_return;
        const std::uint64_t revision = m_backgroundRevision;
        const std::filesystem::path directory = ::Osmium::Core::SettingsService(::Osmium::Core::ExecutableDirectory()).DataDirectory();
        const winrt::apartment_context uiThread;
        ::Osmium::Core::WindowBackground background;
        bool exists = false;
        std::string failure;
        co_await winrt::resume_background();
        try
        {
            const WorkerApartment apartment;
            const ::Osmium::Core::WindowBackgroundStore store(directory);
            exists = store.Exists();
            background = store.Load();
        }
        catch (winrt::hresult_error const& error) { failure = winrt::to_string(error.message()); }
        catch (std::exception const& error) { failure = error.what(); }
        try { co_await uiThread; }
        catch (winrt::hresult_error const& error)
        {
            OutputDebugStringW(error.message().c_str());
            co_return;
        }
        if (m_exiting || revision != m_backgroundRevision) co_return;
        m_windowBackgroundAccent.reset();
        UpdateWindowBackgroundPresentation(exists ? ::winrt::Osmium::ViewModels::WindowBackgroundState::Unreadable :
            ::winrt::Osmium::ViewModels::WindowBackgroundState::Missing);
        try { ApplyWindowAccent(); }
        catch (winrt::hresult_error const& error) { if (m_logging) m_logging->Warn(winrt::to_string(error.message())); }
        catch (std::exception const& error) { if (m_logging) m_logging->Warn(error.what()); }
        if (!failure.empty())
        {
            if (m_logging) m_logging->Warn(failure);
            co_return;
        }
        if (exists && background.png.empty())
        {
            if (m_logging) m_logging->Warn("Could not read the saved window background.");
            co_return;
        }
        if (!exists) co_return;
        try { co_await DisplayWindowBackground(std::move(background), revision); }
        catch (winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn(winrt::to_string(error.message()));
        }
        catch (std::exception const& error) { if (m_logging) m_logging->Warn(error.what()); }
    }

    winrt::fire_and_forget App::ChooseWindowBackground(bool fromUrl)
    {
        const auto lifetime = get_strong();
        if (m_exiting || !m_window || m_settingsViewModel.WindowBackgroundBusy()) co_return;
        m_settingsViewModel.SetWindowBackgroundError(L"");
        m_settingsViewModel.WindowBackgroundBusy(true);
        const std::uint64_t revision = ++m_backgroundRevision;
        m_backgroundCancellation.request_stop();
        m_backgroundCancellation = std::stop_source{};
        const std::stop_token cancellation = m_backgroundCancellation.get_token();
        try
        {
            std::wstring source;
            if (fromUrl)
            {
                using namespace Microsoft::UI::Xaml;
                using namespace Microsoft::UI::Xaml::Controls;
                const FrameworkElement root = m_window.Window().Content().as<FrameworkElement>();
                ContentDialog dialog;
                dialog.XamlRoot(root.XamlRoot());
                dialog.RequestedTheme(root.ActualTheme());
                dialog.Title(::winrt::box_value(::winrt::hstring{LocalizationService::GetString(L"WindowBackground_UrlTitle")}));
                dialog.PrimaryButtonText(::winrt::hstring{LocalizationService::GetString(L"Dialog_Ok")});
                dialog.CloseButtonText(::winrt::hstring{LocalizationService::GetString(L"Dialog_Cancel")});
                dialog.DefaultButton(ContentDialogButton::Primary);
                m_settingsViewModel.WindowBackgroundUrl(L"");
                dialog.Content(m_settingsViewModel);
                dialog.ContentTemplate(winrt::Microsoft::UI::Xaml::Application::Current().Resources().Lookup(
                    box_value(L"WindowBackgroundUrlDialogTemplate")).as<DataTemplate>());
                winrt::Microsoft::UI::Xaml::Data::Binding enabled;
                enabled.Source(m_settingsViewModel);
                enabled.Path(PropertyPath{L"CanImportWindowBackgroundUrl"});
                dialog.SetBinding(ContentDialog::IsPrimaryButtonEnabledProperty(), enabled);
                if (co_await dialog.ShowAsync() == ContentDialogResult::Primary)
                    source = std::wstring(m_settingsViewModel.WindowBackgroundUrl());
                m_settingsViewModel.WindowBackgroundUrl(L"");
            }
            else
            {
                winrt::Microsoft::Windows::Storage::Pickers::FileOpenPicker picker{m_window.AppWindow().Id()};
                for (const wchar_t* extension : {L".jpg", L".jpeg", L".png", L".bmp", L".webp", L".gif"})
                    picker.FileTypeFilter().Append(extension);
                const auto selected = co_await picker.PickSingleFileAsync();
                if (selected) source = std::wstring(selected.Path());
            }
            if (!source.empty() && !m_exiting && !cancellation.stop_requested())
            {
                const std::filesystem::path directory = ::Osmium::Core::SettingsService(::Osmium::Core::ExecutableDirectory()).DataDirectory();
                const winrt::apartment_context uiThread;
                ::Osmium::Core::WindowBackground background;
                std::string failure;
                co_await winrt::resume_background();
                try
                {
                    const WorkerApartment apartment;
                    const ::Osmium::Core::WindowBackgroundStore store(directory);
                    background = fromUrl ? store.ImportUrl(source, cancellation) : store.ImportFile(source, cancellation);
                }
                catch (winrt::hresult_error const& error) { failure = winrt::to_string(error.message()); }
                catch (std::exception const& error) { failure = error.what(); }
                try { co_await uiThread; }
                catch (winrt::hresult_error const& error)
                {
                    OutputDebugStringW(error.message().c_str());
                    co_return;
                }
                if (!m_exiting && !cancellation.stop_requested() && revision == m_backgroundRevision)
                {
                    if (background.png.empty())
                    {
                        if (m_logging && !failure.empty()) m_logging->Warn(failure);
                        m_settingsViewModel.SetWindowBackgroundError(L"Set_BackgroundError");
                    }
                    else
                    {
                        // The new copy has been saved. Until the UI decodes it, it is not usable for accent extraction.
                        m_windowBackgroundAccent.reset();
                        UpdateWindowBackgroundPresentation(::winrt::Osmium::ViewModels::WindowBackgroundState::Unreadable);
                        co_await DisplayWindowBackground(std::move(background), revision);
                    }
                }
            }
        }
        catch (winrt::hresult_error const& error)
        {
            if (!m_exiting) m_settingsViewModel.SetWindowBackgroundError(L"Set_BackgroundError");
            if (m_logging) m_logging->Warn(winrt::to_string(error.message()));
        }
        catch (std::exception const& error)
        {
            if (!m_exiting) m_settingsViewModel.SetWindowBackgroundError(L"Set_BackgroundError");
            if (m_logging) m_logging->Warn(error.what());
        }
        if (!m_exiting) m_settingsViewModel.WindowBackgroundBusy(false);
    }

    void App::RemoveWindowBackground()
    {
        if (m_exiting || m_settingsViewModel.WindowBackgroundBusy()) return;
        m_settingsViewModel.SetWindowBackgroundError(L"");
        try
        {
            const ::Osmium::Core::SettingsService settings(::Osmium::Core::ExecutableDirectory());
            ::Osmium::Core::WindowBackgroundStore(settings.DataDirectory()).Remove();
            m_backgroundCancellation.request_stop();
            ++m_backgroundRevision;
            m_windowBackgroundAccent.reset();
            UpdateWindowBackgroundPresentation(::winrt::Osmium::ViewModels::WindowBackgroundState::Missing);
            ApplyWindowAccent();
            m_window.SetBackground(nullptr, 0.5);
        }
        catch (winrt::hresult_error const& error)
        {
            if (m_logging) m_logging->Warn(winrt::to_string(error.message()));
            m_settingsViewModel.SetWindowBackgroundError(L"Set_BackgroundDeleteError");
        }
        catch (std::exception const& error)
        {
            if (m_logging) m_logging->Warn(error.what());
            m_settingsViewModel.SetWindowBackgroundError(L"Set_BackgroundDeleteError");
        }
    }
}
