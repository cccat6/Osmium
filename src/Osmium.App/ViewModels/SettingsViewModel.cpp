#include "XamlWorkaround.h"
#include "ViewModels/SettingsViewModel.h"
#if __has_include("ViewModels/SettingsViewModel.g.cpp")
#include "ViewModels/SettingsViewModel.g.cpp"
#endif

import std;
import Osmium.Core.AppVersionInfo;
import Osmium.Core.LocalizationService;
import Osmium.Core.OsmiumSettings;

namespace winrt::Osmium::ViewModels::implementation
{
    void SettingsViewModel::ManagedAccount(::winrt::Osmium::ViewModels::AccountViewModel const& account)
    {
        if (m_managedAccount == account) return;
        m_managedAccount = account;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ManagedAccount"});
    }

    void SettingsViewModel::RequestDeviceSidebarVisibility(
        ::winrt::Osmium::ViewModels::RemoteDeviceEntry const& device, bool visible)
    {
        if (device) m_deviceSidebarVisibilityRequested(device, visible);
    }

    hstring SettingsViewModel::ApplicationVersion() const
    {
        return hstring{::Osmium::Core::AppVersionInfo::Current()};
    }

    hstring SettingsViewModel::ApplicationBuild() const
    {
        return hstring{::Osmium::Core::AppVersionInfo::BuildIdentifier()};
    }

    namespace
    {
        constexpr std::array<std::pair<int32_t, int32_t>, 8> VideoResolutions{{
            {0, 0}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}, {5120, 2880}, {7680, 4320}}};
        constexpr std::array<int32_t, 11> VideoFrameRates{-1, -2, 30, 60, 90, 120, 144, 165, 240, 360, 460};

        double ClampAdvancedNumber(double value, double fallback, double minimum, double maximum) noexcept
        {
            if (!std::isfinite(value)) value = fallback;
            return std::clamp(std::round(value), minimum, maximum);
        }
    }

    void SettingsViewModel::Notify(wchar_t const* propertyName)
    {
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{propertyName});
    }

    void SettingsViewModel::SystemServiceStatus(hstring const& value)
    {
        if (m_systemServiceStatus == value) return;
        m_systemServiceStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SystemServiceStatus"});
    }

    void SettingsViewModel::LanguageIndex(int32_t value)
    {
        if (m_languageIndex == value) return;
        m_languageIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"LanguageIndex"});
    }

    void SettingsViewModel::LanguageRestartRequired(bool value)
    {
        if (m_languageRestartRequired == value) return;
        m_languageRestartRequired = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{ L"LanguageRestartRequired" });
    }

    void SettingsViewModel::SetWindowBackgroundState(WindowBackgroundState state, bool hasAccent, bool hasManualAccent)
    {
        if (m_backgroundState == state && m_backgroundHasAccent == hasAccent && m_hasManualAccent == hasManualAccent) return;
        m_backgroundState = state;
        m_backgroundHasAccent = hasAccent;
        m_hasManualAccent = hasManualAccent;
        for (wchar_t const* name : {L"BackgroundState", L"BackgroundAccentVisibility", L"BackgroundRemoveVisibility",
            L"BackgroundFileActionKey", L"CanRemoveWindowBackground", L"CanUseBackgroundAccent", L"CanResetAccent",
            L"WindowBackgroundDescription", L"BackgroundAccentDescription"})
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
    }

    ::winrt::Microsoft::UI::Xaml::Visibility SettingsViewModel::BackgroundAccentVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_backgroundState == WindowBackgroundState::Ready ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility SettingsViewModel::BackgroundRemoveVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_backgroundState != WindowBackgroundState::Missing ? Visibility::Visible : Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility SettingsViewModel::BackgroundBusyVisibility() const noexcept
    {
        using ::winrt::Microsoft::UI::Xaml::Visibility;
        return m_windowBackgroundBusy ? Visibility::Visible : Visibility::Collapsed;
    }

    hstring SettingsViewModel::BackgroundFileActionKey() const
    {
        return m_backgroundState == WindowBackgroundState::Missing ? L"Xaml_BackgroundFile_Content" : L"Xaml_BackgroundChange_Content";
    }

    hstring SettingsViewModel::WindowBackgroundDescription() const
    {
        return ::Osmium::Core::LocalizationService::GetString(m_backgroundState == WindowBackgroundState::Unreadable
            ? L"Set_BackgroundError" : L"Set_MainBackgroundHint");
    }

    hstring SettingsViewModel::BackgroundAccentDescription() const
    {
        return ::Osmium::Core::LocalizationService::GetString(m_useBackgroundAccent && !m_backgroundHasAccent
            ? L"Set_BackgroundAccentNeutral" : L"Set_BackgroundAccentHint");
    }

    hstring SettingsViewModel::WindowBackgroundErrorText() const
    {
        return m_backgroundErrorKey.empty() ? hstring{} :
            hstring{::Osmium::Core::LocalizationService::GetString(std::wstring_view(m_backgroundErrorKey))};
    }

    void SettingsViewModel::WindowBackgroundErrorOpen(bool value)
    {
        if (!value) SetWindowBackgroundError(L"");
    }

    void SettingsViewModel::SetWindowBackgroundError(hstring const& key)
    {
        if (m_backgroundErrorKey == key) return;
        m_backgroundErrorKey = key;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WindowBackgroundErrorText"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WindowBackgroundErrorOpen"});
    }

    void SettingsViewModel::RefreshBackgroundLocalization()
    {
        for (wchar_t const* name : {L"WindowBackgroundDescription", L"BackgroundAccentDescription", L"WindowBackgroundErrorText"})
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{name});
    }

    void SettingsViewModel::WindowBackgroundBusy(bool value)
    {
        if (m_windowBackgroundBusy == value) return;
        m_windowBackgroundBusy = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WindowBackgroundBusy"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"BackgroundBusyVisibility"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanChooseWindowBackground"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanRemoveWindowBackground"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanUseBackgroundAccent"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanChooseAccent"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanResetAccent"});
    }

    void SettingsViewModel::UseBackgroundAccent(bool value)
    {
        if (m_useBackgroundAccent == value) return;
        m_useBackgroundAccent = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UseBackgroundAccent"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"BackgroundAccentDescription"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanResetAccent"});
    }

    void SettingsViewModel::ThemeIndex(int32_t value)
    {
        if (m_themeIndex == value) return;
        m_themeIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ThemeIndex"});
    }

    void SettingsViewModel::ConnectionModeIndex(int32_t value)
    {
        if (m_connectionModeIndex == value) return;
        m_connectionModeIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ConnectionModeIndex"});
    }

    void SettingsViewModel::UiDisplayModeIndex(int32_t value)
    {
        value = std::clamp(value, 0, 2);
        if (m_uiDisplayModeIndex == value) return;
        m_uiDisplayModeIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UiDisplayModeIndex"});
    }

    void SettingsViewModel::HostDisplayBehaviorIndex(int32_t value)
    {
        value = std::clamp(value, 0, 3);
        if (m_hostDisplayBehaviorIndex == value) return;
        m_hostDisplayBehaviorIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostDisplayBehaviorIndex"});
    }

    void SettingsViewModel::HostDisplayBehaviorEnabled(bool value)
    {
        if (m_hostDisplayBehaviorEnabled == value) return;
        m_hostDisplayBehaviorEnabled = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostDisplayBehaviorEnabled"});
    }

    void SettingsViewModel::AdvancedSettingsUnlocked(bool value)
    {
        if (m_advancedSettingsUnlocked == value) return;
        m_advancedSettingsUnlocked = value;
        Notify(L"AdvancedSettingsUnlocked");
        Notify(L"AdvancedSettingsControlOpacity");
        Notify(L"AdvancedSettingsControlHitTestVisible");
        Notify(L"KcpTuningEnabled");
        Notify(L"RelayUpgradeTuningEnabled");
    }

    void SettingsViewModel::AdvStunProbeTimeoutMs(double value)
    {
        SetAdvancedProperty(m_advStunProbeTimeoutMs, ClampAdvancedNumber(value, 3500, 1000, 10000), L"AdvStunProbeTimeoutMs");
    }

    void SettingsViewModel::AdvP2pPunchTimeoutMs(double value)
    {
        SetAdvancedProperty(m_advP2pPunchTimeoutMs, ClampAdvancedNumber(value, 1800, 600, 6000), L"AdvP2pPunchTimeoutMs");
    }

    void SettingsViewModel::AdvP2pMaxAttempts(double value)
    {
        SetAdvancedProperty(m_advP2pMaxAttempts, ClampAdvancedNumber(value, 2, 1, 5), L"AdvP2pMaxAttempts");
    }

    void SettingsViewModel::AdvKcpModeIndex(int32_t value)
    {
        value = std::clamp(value, 0, 1);
        if (m_advKcpModeIndex == value) return;
        m_advKcpModeIndex = value;
        Notify(L"AdvKcpModeIndex");
        Notify(L"KcpTuningEnabled");
    }

    void SettingsViewModel::AdvKcpIntervalMs(double value)
    {
        SetAdvancedProperty(m_advKcpIntervalMs, ClampAdvancedNumber(value, 10, 5, 40), L"AdvKcpIntervalMs");
    }

    void SettingsViewModel::AdvKcpMinRtoMs(double value)
    {
        SetAdvancedProperty(m_advKcpMinRtoMs, ClampAdvancedNumber(value, 20, 10, 100), L"AdvKcpMinRtoMs");
    }

    void SettingsViewModel::AdvKcpWndSize(double value)
    {
        SetAdvancedProperty(m_advKcpWndSize, ClampAdvancedNumber(value, 128, 32, 512), L"AdvKcpWndSize");
    }

    void SettingsViewModel::AdvRelayAutoUpgradeP2p(bool value)
    {
        if (m_advRelayAutoUpgradeP2p == value) return;
        m_advRelayAutoUpgradeP2p = value;
        Notify(L"AdvRelayAutoUpgradeP2p");
        Notify(L"RelayUpgradeTuningEnabled");
    }

    void SettingsViewModel::AdvRelayUpgradeInitialDelaySec(double value)
    {
        SetAdvancedProperty(m_advRelayUpgradeInitialDelaySec, ClampAdvancedNumber(value, 1, 1, 120), L"AdvRelayUpgradeInitialDelaySec");
    }

    void SettingsViewModel::AdvRelayUpgradeIntervalSec(double value)
    {
        SetAdvancedProperty(m_advRelayUpgradeIntervalSec, ClampAdvancedNumber(value, 15, 10, 180), L"AdvRelayUpgradeIntervalSec");
    }

    void SettingsViewModel::AdvRelayMaxVideoQueueKb(double value)
    {
        SetAdvancedProperty(m_advRelayMaxVideoQueueKb, ClampAdvancedNumber(value, 512, 128, 2048), L"AdvRelayMaxVideoQueueKb");
    }

    void SettingsViewModel::AdvRelaySendWindowMaxKb(double value)
    {
        SetAdvancedProperty(m_advRelaySendWindowMaxKb, ClampAdvancedNumber(value, 1024, 256, 4096), L"AdvRelaySendWindowMaxKb");
    }

    void SettingsViewModel::AdvRelayConnectTimeoutMs(double value)
    {
        SetAdvancedProperty(m_advRelayConnectTimeoutMs, ClampAdvancedNumber(value, 12000, 4000, 30000), L"AdvRelayConnectTimeoutMs");
    }

    void SettingsViewModel::AdvRelaySilenceTimeoutMs(double value)
    {
        SetAdvancedProperty(m_advRelaySilenceTimeoutMs, ClampAdvancedNumber(value, 4000, 2000, 15000), L"AdvRelaySilenceTimeoutMs");
    }

    void SettingsViewModel::AdvRelayMaxBitrateKbps(double value)
    {
        SetAdvancedProperty(m_advRelayMaxBitrateKbps, ClampAdvancedNumber(value, 16000, 2000, 60000), L"AdvRelayMaxBitrateKbps");
    }

    void SettingsViewModel::AdvSwapChainBufferCountIndex(int32_t value)
    {
        SetAdvancedProperty(m_advSwapChainBufferCountIndex, std::clamp(value, 0, 1), L"AdvSwapChainBufferCountIndex");
    }

    void SettingsViewModel::AdvPresentSyncModeIndex(int32_t value)
    {
        SetAdvancedProperty(m_advPresentSyncModeIndex, std::clamp(value, 0, 2), L"AdvPresentSyncModeIndex");
    }

    void SettingsViewModel::AdvSwDecodeThreads(double value)
    {
        SetAdvancedProperty(m_advSwDecodeThreads, ClampAdvancedNumber(value, 4, 0, 16), L"AdvSwDecodeThreads");
    }

    void SettingsViewModel::AdvHostGpuZeroCopyEncode(bool value)
    {
        SetAdvancedProperty(m_advHostGpuZeroCopyEncode, value, L"AdvHostGpuZeroCopyEncode");
    }

    void SettingsViewModel::AdvHostFecModeIndex(int32_t value)
    {
        SetAdvancedProperty(m_advHostFecModeIndex, std::clamp(value, 0, 1), L"AdvHostFecModeIndex");
    }

    void SettingsViewModel::AdvHostCaptureModeIndex(int32_t value)
    {
        SetAdvancedProperty(m_advHostCaptureModeIndex, std::clamp(value, 0, 1), L"AdvHostCaptureModeIndex");
    }

    void SettingsViewModel::AutomaticRelayFallback(bool value)
    {
        if (m_automaticRelayFallback == value) return;
        m_automaticRelayFallback = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AutomaticRelayFallback"});
    }

    void SettingsViewModel::MuteHostSpeakers(bool value)
    {
        if (m_muteHostSpeakers == value) return;
        m_muteHostSpeakers = value;
        Notify(L"MuteHostSpeakers");
    }

    void SettingsViewModel::AbsoluteMouseMode(bool value)
    {
        if (m_absoluteMouseMode == value) return;
        m_absoluteMouseMode = value;
        Notify(L"AbsoluteMouseMode");
    }

    void SettingsViewModel::AbsoluteTouchMode(bool value)
    {
        if (m_absoluteTouchMode == value) return;
        m_absoluteTouchMode = value;
        Notify(L"AbsoluteTouchMode");
    }

    void SettingsViewModel::SwapMouseButtons(bool value)
    {
        if (m_swapMouseButtons == value) return;
        m_swapMouseButtons = value;
        Notify(L"SwapMouseButtons");
    }

    void SettingsViewModel::ReverseScrollDirection(bool value)
    {
        if (m_reverseScrollDirection == value) return;
        m_reverseScrollDirection = value;
        Notify(L"ReverseScrollDirection");
    }

    void SettingsViewModel::MultiController(bool value)
    {
        if (m_multiController == value) return;
        m_multiController = value;
        Notify(L"MultiController");
    }

    void SettingsViewModel::SwapFaceButtons(bool value)
    {
        if (m_swapFaceButtons == value) return;
        m_swapFaceButtons = value;
        Notify(L"SwapFaceButtons");
    }

    void SettingsViewModel::GamepadMouse(bool value)
    {
        if (m_gamepadMouse == value) return;
        m_gamepadMouse = value;
        Notify(L"GamepadMouse");
    }

    void SettingsViewModel::BackgroundGamepad(bool value)
    {
        if (m_backgroundGamepad == value) return;
        m_backgroundGamepad = value;
        Notify(L"BackgroundGamepad");
    }

    void SettingsViewModel::MuteOnFocusLoss(bool value)
    {
        if (m_muteOnFocusLoss == value) return;
        m_muteOnFocusLoss = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"MuteOnFocusLoss"});
    }

    void SettingsViewModel::EncoderGpuIndex(int32_t value)
    {
        if (m_encoderGpuIndex == value) return;
        m_encoderGpuIndex = value;
        Notify(L"EncoderGpuIndex");
    }

    void SettingsViewModel::DecoderGpuIndex(int32_t value)
    {
        if (m_decoderGpuIndex == value) return;
        m_decoderGpuIndex = value;
        Notify(L"DecoderGpuIndex");
    }

    int32_t SettingsViewModel::RecommendedVideoBitrate() const noexcept
    {
        return ::Osmium::Core::OsmiumSettings::GetDefaultBitrateKbps(m_videoWidth, m_videoHeight,
            ::Osmium::Core::OsmiumSettings::ResolveStreamFps(m_videoFrameRate), m_enableYuv444);
    }

    void SettingsViewModel::UpdateVideoBitrate(int32_t value)
    {
        value = std::clamp(value, 500, m_unlockBitrate ? 500000 : 150000);
        if (m_videoBitrate != value)
        {
            m_videoBitrate = value;
            Notify(L"VideoBitrate");
            Notify(L"VideoBitrateLabel");
        }
        Notify(L"BitrateResetVisibility");
    }

    void SettingsViewModel::RefreshVideoBitrate()
    {
        if (m_autoAdjustBitrate) UpdateVideoBitrate(RecommendedVideoBitrate());
        Notify(L"RecommendedBitrateLabel");
        Notify(L"BitrateResetVisibility");
    }

    void SettingsViewModel::VideoBitrate(double value)
    {
        if (!std::isfinite(value)) return;
        const int32_t bitrate = static_cast<int32_t>(std::round(std::clamp(value, 500.0, VideoBitrateMaximum()) / 500.0) * 500.0);
        if (m_videoBitrate == bitrate) return;
        const bool wasAutomatic = m_autoAdjustBitrate;
        m_autoAdjustBitrate = false;
        UpdateVideoBitrate(bitrate);
        if (wasAutomatic) Notify(L"AutoAdjustBitrate");
    }

    void SettingsViewModel::AutoAdjustBitrate(bool value)
    {
        if (m_autoAdjustBitrate == value) return;
        m_autoAdjustBitrate = value;
        if (value) UpdateVideoBitrate(RecommendedVideoBitrate());
        Notify(L"AutoAdjustBitrate");
    }

    void SettingsViewModel::UnlockBitrate(bool value)
    {
        if (m_unlockBitrate == value) return;
        m_unlockBitrate = value;
        m_videoBitrate = std::clamp(m_autoAdjustBitrate ? RecommendedVideoBitrate() : m_videoBitrate,
            500, m_unlockBitrate ? 500000 : 150000);
        Notify(L"VideoBitrateMaximum");
        Notify(L"VideoBitrate");
        Notify(L"VideoBitrateLabel");
        Notify(L"BitrateResetVisibility");
        Notify(L"UnlockBitrate");
    }

    void SettingsViewModel::SetVideoBitrate(int32_t value, bool automatic, bool unlocked)
    {
        m_autoAdjustBitrate = automatic;
        m_unlockBitrate = unlocked;
        m_videoBitrate = std::clamp(value, 500, m_unlockBitrate ? 500000 : 150000);
        Notify(L"VideoBitrateMaximum");
        Notify(L"VideoBitrate");
        Notify(L"VideoBitrateLabel");
        Notify(L"AutoAdjustBitrate");
        Notify(L"UnlockBitrate");
        Notify(L"RecommendedBitrateLabel");
        Notify(L"BitrateResetVisibility");
    }

    void SettingsViewModel::ResetVideoBitrate()
    {
        AutoAdjustBitrate(true);
        UpdateVideoBitrate(RecommendedVideoBitrate());
    }

    hstring SettingsViewModel::VideoBitrateLabel() const
    {
        std::wstring label = ::Osmium::Core::LocalizationService::GetString(L"Settings_ClientBitrateFmt");
        const std::size_t marker = label.find(L"{0:F1}");
        if (marker != std::wstring::npos) label.replace(marker, 6, std::format(L"{:.1f}", m_videoBitrate / 1000.0));
        return hstring(label);
    }

    hstring SettingsViewModel::RecommendedBitrateLabel() const
    {
        const std::array args{std::format(L"{:.0f}", RecommendedVideoBitrate() / 1000.0)};
        return hstring(::Osmium::Core::LocalizationService::Format(L"Set_ResetRec", args));
    }

    ::winrt::Microsoft::UI::Xaml::Visibility SettingsViewModel::BitrateResetVisibility() const noexcept
    {
        return m_videoBitrate != std::clamp(RecommendedVideoBitrate(), 500, m_unlockBitrate ? 500000 : 150000)
            ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
    }

    int32_t SettingsViewModel::VideoResolutionIndex() const noexcept
    {
        for (std::size_t i = 0; i < VideoResolutions.size(); ++i)
            if (VideoResolutions[i].first == m_videoWidth && VideoResolutions[i].second == m_videoHeight)
                return static_cast<int32_t>(i);
        return static_cast<int32_t>(VideoResolutions.size());
    }

    void SettingsViewModel::VideoResolutionIndex(int32_t value)
    {
        if (value < 0 || static_cast<std::size_t>(value) >= VideoResolutions.size()) return;
        const auto [width, height] = VideoResolutions[value];
        SetVideoResolution(width, height);
    }

    void SettingsViewModel::SetVideoResolution(int32_t width, int32_t height)
    {
        if (width <= 0 || height <= 0) width = height = 0;
        else
        {
            width = std::clamp(width, 256, 8192) & ~1;
            height = std::clamp(height, 144, 4320) & ~1;
        }
        if (m_videoWidth == width && m_videoHeight == height) return;
        m_videoWidth = width;
        m_videoHeight = height;
        RefreshVideoBitrate();
        Notify(L"VideoWidth");
        Notify(L"VideoHeight");
        Notify(L"VideoResolutionIndex");
        Notify(L"CustomResolutionVisibility");
        Notify(L"CustomResolutionLabel");
    }

    int32_t SettingsViewModel::VideoFrameRateIndex() const noexcept
    {
        for (std::size_t i = 0; i < VideoFrameRates.size(); ++i)
            if (VideoFrameRates[i] == m_videoFrameRate) return static_cast<int32_t>(i);
        return static_cast<int32_t>(VideoFrameRates.size());
    }

    void SettingsViewModel::VideoFrameRateIndex(int32_t value)
    {
        if (value < 0 || static_cast<std::size_t>(value) >= VideoFrameRates.size()) return;
        SetVideoFrameRate(VideoFrameRates[value]);
    }

    void SettingsViewModel::SetVideoFrameRate(int32_t value)
    {
        if (value != -1 && value != -2) value = std::clamp(value, 10, 460);
        if (m_videoFrameRate == value) return;
        m_videoFrameRate = value;
        RefreshVideoBitrate();
        Notify(L"VideoFrameRate");
        Notify(L"VideoFrameRateIndex");
        Notify(L"CustomFrameRateVisibility");
        Notify(L"CustomFrameRateLabel");
    }

    hstring SettingsViewModel::CustomResolutionLabel() const
    {
        const std::array args{std::to_wstring(m_videoWidth), std::to_wstring(m_videoHeight)};
        return hstring(::Osmium::Core::LocalizationService::Format(L"Set_ResCustomLabel", args));
    }

    hstring SettingsViewModel::CustomFrameRateLabel() const
    {
        const std::array args{std::to_wstring(m_videoFrameRate)};
        return hstring(::Osmium::Core::LocalizationService::Format(L"Settings_FrameRateFmt", args));
    }

    ::winrt::Microsoft::UI::Xaml::Visibility SettingsViewModel::CustomResolutionVisibility() const noexcept
    {
        return VideoResolutionIndex() == static_cast<int32_t>(VideoResolutions.size())
            ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
    }

    ::winrt::Microsoft::UI::Xaml::Visibility SettingsViewModel::CustomFrameRateVisibility() const noexcept
    {
        return VideoFrameRateIndex() == static_cast<int32_t>(VideoFrameRates.size())
            ? ::winrt::Microsoft::UI::Xaml::Visibility::Visible : ::winrt::Microsoft::UI::Xaml::Visibility::Collapsed;
    }

    void SettingsViewModel::RefreshVideoLocalization()
    {
        Notify(L"CustomResolutionLabel");
        Notify(L"CustomFrameRateLabel");
        Notify(L"VideoBitrateLabel");
        Notify(L"RecommendedBitrateLabel");
    }

    void SettingsViewModel::VideoCodecIndex(int32_t value)
    {
        if (m_videoCodecIndex == value) return;
        m_videoCodecIndex = value;
        Notify(L"VideoCodecIndex");
    }

    void SettingsViewModel::VideoDecoderIndex(int32_t value)
    {
        if (m_videoDecoderIndex == value) return;
        m_videoDecoderIndex = value;
        Notify(L"VideoDecoderIndex");
    }

    void SettingsViewModel::AudioChannelsIndex(int32_t value)
    {
        if (m_audioChannelsIndex == value) return;
        m_audioChannelsIndex = value;
        Notify(L"AudioChannelsIndex");
    }

    void SettingsViewModel::StreamWindowModeIndex(int32_t value)
    {
        if (m_streamWindowModeIndex == value) return;
        m_streamWindowModeIndex = value;
        Notify(L"StreamWindowModeIndex");
    }

    void SettingsViewModel::RemoteDisplayModeIndex(int32_t value)
    {
        if (m_remoteDisplayModeIndex == value) return;
        m_remoteDisplayModeIndex = value;
        Notify(L"RemoteDisplayModeIndex");
    }

    void SettingsViewModel::EnableVsync(bool value)
    {
        if (m_enableVsync == value) return;
        m_enableVsync = value;
        Notify(L"EnableVsync");
    }

    void SettingsViewModel::EnableFramePacing(bool value)
    {
        if (m_enableFramePacing == value) return;
        m_enableFramePacing = value;
        Notify(L"EnableFramePacing");
    }

    void SettingsViewModel::EnableHdr(bool value)
    {
        if (m_enableHdr == value) return;
        m_enableHdr = value;
        Notify(L"EnableHdr");
    }

    void SettingsViewModel::EnableYuv444(bool value)
    {
        if (m_enableYuv444 == value) return;
        m_enableYuv444 = value;
        RefreshVideoBitrate();
        Notify(L"EnableYuv444");
    }

    void SettingsViewModel::ShowConnectionWarnings(bool value)
    {
        if (m_showConnectionWarnings == value) return;
        m_showConnectionWarnings = value;
        Notify(L"ShowConnectionWarnings");
    }

    void SettingsViewModel::ShowConfigurationWarnings(bool value)
    {
        if (m_showConfigurationWarnings == value) return;
        m_showConfigurationWarnings = value;
        Notify(L"ShowConfigurationWarnings");
    }

    void SettingsViewModel::ShowPerformanceOverlay(bool value)
    {
        if (m_showPerformanceOverlay == value) return;
        m_showPerformanceOverlay = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ShowPerformanceOverlay"});
    }

    void SettingsViewModel::ShowLaunchAnimation(bool value)
    {
        if (m_showLaunchAnimation == value) return;
        m_showLaunchAnimation = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ShowLaunchAnimation"});
    }

    void SettingsViewModel::BossKeyText(hstring const& value)
    {
        if (m_bossKeyText == value) return;
        m_bossKeyText = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"BossKeyText"});
    }

    void SettingsViewModel::AllowRemoteControl(bool value)
    {
        if (m_allowRemoteControl == value) return;
        m_allowRemoteControl = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AllowRemoteControl"});
    }

    void SettingsViewModel::CloseToTray(bool value)
    {
        if (m_closeToTray == value) return;
        m_closeToTray = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CloseToTray"});
    }

    void SettingsViewModel::HideToTrayOnMinimize(bool value)
    {
        if (m_hideToTrayOnMinimize == value) return;
        m_hideToTrayOnMinimize = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HideToTrayOnMinimize"});
    }

    void SettingsViewModel::ConfirmRemoteWindowClose(bool value)
    {
        if (m_confirmRemoteWindowClose == value) return;
        m_confirmRemoteWindowClose = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ConfirmRemoteWindowClose"});
    }

    void SettingsViewModel::KeepAwake(bool value)
    {
        if (m_keepAwake == value) return;
        m_keepAwake = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"KeepAwake"});
    }

    void SettingsViewModel::ShowSameAccountDevicesInSidebar(bool value)
    {
        if (m_showSameAccountDevicesInSidebar == value) return;
        m_showSameAccountDevicesInSidebar = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ShowSameAccountDevicesInSidebar"});
    }

    void SettingsViewModel::ShowLocalDeviceInSidebar(bool value)
    {
        if (m_showLocalDeviceInSidebar == value) return;
        m_showLocalDeviceInSidebar = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ShowLocalDeviceInSidebar"});
    }

    void SettingsViewModel::ShowSameAccountDevicesLabel(hstring const& value)
    {
        if (m_showSameAccountDevicesLabel == value) return;
        m_showSameAccountDevicesLabel = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ShowSameAccountDevicesLabel"});
    }

    void SettingsViewModel::ShowLocalDeviceLabel(hstring const& value)
    {
        if (m_showLocalDeviceLabel == value) return;
        m_showLocalDeviceLabel = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ShowLocalDeviceLabel"});
    }

    void SettingsViewModel::AutoStart(bool value)
    {
        if (m_autoStart == value) return;
        m_autoStart = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"AutoStart"});
    }

    void SettingsViewModel::ServiceAutoStart(bool value)
    {
        if (m_serviceAutoStart == value) return;
        m_serviceAutoStart = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"ServiceAutoStart"});
    }

    void SettingsViewModel::RequireApproval(bool value)
    {
        if (m_requireApproval == value) return;
        m_requireApproval = value;
        if (value) UseFixedAccessCode(false);
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RequireApproval"});
    }

    void SettingsViewModel::EnableEncryption(bool value)
    {
        if (m_enableEncryption == value) return;
        m_enableEncryption = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"EnableEncryption"});
    }

    void SettingsViewModel::HostCaptureAudio(bool value)
    {
        if (m_hostCaptureAudio == value) return;
        m_hostCaptureAudio = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostCaptureAudio"});
    }

    void SettingsViewModel::HostAllowInputControl(bool value)
    {
        if (m_hostAllowInputControl == value) return;
        m_hostAllowInputControl = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostAllowInputControl"});
    }

    void SettingsViewModel::HostCaptureCursor(bool value)
    {
        if (m_hostCaptureCursor == value) return;
        m_hostCaptureCursor = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostCaptureCursor"});
    }

    void SettingsViewModel::HostAllowRemoteDriverMgmt(bool value)
    {
        if (m_hostAllowRemoteDriverMgmt == value) return;
        m_hostAllowRemoteDriverMgmt = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostAllowRemoteDriverMgmt"});
    }

    void SettingsViewModel::HostRequireDriverConfirm(bool value)
    {
        if (m_hostRequireDriverConfirm == value) return;
        m_hostRequireDriverConfirm = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostRequireDriverConfirm"});
    }

    void SettingsViewModel::HostAllowRemotePower(bool value)
    {
        if (m_hostAllowRemotePower == value) return;
        m_hostAllowRemotePower = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostAllowRemotePower"});
    }

    void SettingsViewModel::HostAllowQuickLaunch(bool value)
    {
        if (m_hostAllowQuickLaunch == value) return;
        m_hostAllowQuickLaunch = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostAllowQuickLaunch"});
    }

    void SettingsViewModel::HostAllowFileTransfer(bool value)
    {
        if (m_hostAllowFileTransfer == value) return;
        m_hostAllowFileTransfer = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostAllowFileTransfer"});
    }

    void SettingsViewModel::HostAllowVirtualKeyboard(bool value)
    {
        if (m_hostAllowVirtualKeyboard == value) return;
        m_hostAllowVirtualKeyboard = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostAllowVirtualKeyboard"});
    }

    void SettingsViewModel::HostWakeDisplayOnConnect(bool value)
    {
        if (m_hostWakeDisplayOnConnect == value) return;
        m_hostWakeDisplayOnConnect = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostWakeDisplayOnConnect"});
    }

    void SettingsViewModel::HostDisableEnergySaver(bool value)
    {
        if (m_hostDisableEnergySaver == value) return;
        m_hostDisableEnergySaver = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostDisableEnergySaver"});
    }

    void SettingsViewModel::HostNotifyOnConnect(bool value)
    {
        if (m_hostNotifyOnConnect == value) return;
        m_hostNotifyOnConnect = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostNotifyOnConnect"});
    }

    void SettingsViewModel::HostFlashTaskbarOnConnect(bool value)
    {
        if (m_hostFlashTaskbarOnConnect == value) return;
        m_hostFlashTaskbarOnConnect = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostFlashTaskbarOnConnect"});
    }

    void SettingsViewModel::HostLockWindowDuringRemote(bool value)
    {
        if (m_hostLockWindowDuringRemote == value) return;
        m_hostLockWindowDuringRemote = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostLockWindowDuringRemote"});
    }

    void SettingsViewModel::HostLockScreenAfterSession(bool value)
    {
        if (m_hostLockScreenAfterSession == value) return;
        m_hostLockScreenAfterSession = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostLockScreenAfterSession"});
    }

    void SettingsViewModel::HostPopupWindowOnConnect(bool value)
    {
        if (m_hostPopupWindowOnConnect == value) return;
        m_hostPopupWindowOnConnect = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostPopupWindowOnConnect"});
        if (!value && m_hostPopupWindowOnlyNonSameAccount)
        {
            m_hostPopupWindowOnlyNonSameAccount = false;
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostPopupWindowOnlyNonSameAccount"});
        }
    }

    void SettingsViewModel::HostPopupWindowOnlyNonSameAccount(bool value)
    {
        if (m_hostPopupWindowOnlyNonSameAccount == value) return;
        m_hostPopupWindowOnlyNonSameAccount = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostPopupWindowOnlyNonSameAccount"});
        if (value && !m_hostPopupWindowOnConnect)
        {
            m_hostPopupWindowOnConnect = true;
            m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostPopupWindowOnConnect"});
        }
    }

    void SettingsViewModel::HostUsePrivacyWallpaper(bool value)
    {
        if (m_hostUsePrivacyWallpaper == value) return;
        m_hostUsePrivacyWallpaper = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostUsePrivacyWallpaper"});
    }

    void SettingsViewModel::EnableSharedClipboard(bool value)
    {
        if (m_enableSharedClipboard == value) return;
        m_enableSharedClipboard = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"EnableSharedClipboard"});
    }

    void SettingsViewModel::SharedClipboardImages(bool value)
    {
        if (m_sharedClipboardImages == value) return;
        m_sharedClipboardImages = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"SharedClipboardImages"});
    }

    void SettingsViewModel::HostAllowPrivacyScreen(bool value)
    {
        if (m_hostAllowPrivacyScreen == value) return;
        m_hostAllowPrivacyScreen = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostAllowPrivacyScreen"});
    }

    void SettingsViewModel::HostMaxWidth(hstring const& value)
    {
        if (m_hostMaxWidth == value) return;
        m_hostMaxWidth = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostMaxWidth"});
    }

    void SettingsViewModel::HostMaxHeight(hstring const& value)
    {
        if (m_hostMaxHeight == value) return;
        m_hostMaxHeight = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostMaxHeight"});
    }

    void SettingsViewModel::HostMaxFps(hstring const& value)
    {
        if (m_hostMaxFps == value) return;
        m_hostMaxFps = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostMaxFps"});
    }

    void SettingsViewModel::HostLimitVideoRates(bool value)
    {
        if (m_hostLimitVideoRates == value) return;
        m_hostLimitVideoRates = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostLimitVideoRates"});
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostVideoRateLimitsVisibility"});
    }

    void SettingsViewModel::HostFixedFrameRate(bool value)
    {
        if (m_hostFixedFrameRate == value) return;
        m_hostFixedFrameRate = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostFixedFrameRate"});
    }

    void SettingsViewModel::HostMaxBitrate(hstring const& value)
    {
        if (m_hostMaxBitrate == value) return;
        m_hostMaxBitrate = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"HostMaxBitrate"});
    }

    void SettingsViewModel::FixedAccessCode(hstring const& value)
    {
        if (m_fixedAccessCode == value) return;
        m_fixedAccessCode = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"FixedAccessCode"});
    }

    void SettingsViewModel::UseFixedAccessCode(bool value)
    {
        if (m_useFixedAccessCode == value) return;
        m_useFixedAccessCode = value;
        if (value) RequireApproval(false);
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UseFixedAccessCode"});
    }

    void SettingsViewModel::RefreshPolicyIndex(int32_t value)
    {
        if (m_refreshPolicyIndex == value) return;
        m_refreshPolicyIndex = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"RefreshPolicyIndex"});
    }

    void SettingsViewModel::CredentialDeviceId(hstring const& value)
    {
        if (m_credentialDeviceId == value) return;
        m_credentialDeviceId = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CredentialDeviceId"});
    }

    void SettingsViewModel::Passphrase(hstring const& value)
    {
        if (m_passphrase == value) return;
        m_passphrase = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"Passphrase"});
    }

    void SettingsViewModel::CredentialUsername(hstring const& value)
    {
        if (m_credentialUsername == value) return;
        m_credentialUsername = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CredentialUsername"});
    }

    void SettingsViewModel::CredentialSecret(hstring const& value)
    {
        if (m_credentialSecret == value) return;
        m_credentialSecret = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CredentialSecret"});
    }

    void SettingsViewModel::CredentialPrivateKey(hstring const& value)
    {
        if (m_credentialPrivateKey == value) return;
        m_credentialPrivateKey = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CredentialPrivateKey"});
    }

    void SettingsViewModel::CredentialHostKey(hstring const& value)
    {
        if (m_credentialHostKey == value) return;
        m_credentialHostKey = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CredentialHostKey"});
    }

    void SettingsViewModel::StoredCredentials(hstring const& value)
    {
        if (m_storedCredentials == value) return;
        m_storedCredentials = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"StoredCredentials"});
    }

    void SettingsViewModel::WallpaperDeviceId(hstring const& value)
    {
        if (m_wallpaperDeviceId == value) return;
        m_wallpaperDeviceId = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WallpaperDeviceId"});
    }

    void SettingsViewModel::WallpaperPath(hstring const& value)
    {
        if (m_wallpaperPath == value) return;
        m_wallpaperPath = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WallpaperPath"});
    }

    void SettingsViewModel::LogSizeText(hstring const& value)
    {
        if (m_logSizeText == value) return;
        m_logSizeText = value;
        Notify(L"LogSizeText");
    }

    void SettingsViewModel::LogDescription(hstring const& value)
    {
        if (m_logDescription == value) return;
        m_logDescription = value;
        Notify(L"LogDescription");
    }

    void SettingsViewModel::LogStatus(hstring const& value)
    {
        if (m_logStatus == value) return;
        m_logStatus = value;
        Notify(L"LogStatus");
        Notify(L"LogStatusVisibility");
    }

    void SettingsViewModel::WakeMac(hstring const& value)
    {
        if (m_wakeMac == value) return;
        m_wakeMac = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WakeMac"});
    }

    void SettingsViewModel::WakeBroadcast(hstring const& value)
    {
        if (m_wakeBroadcast == value) return;
        m_wakeBroadcast = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WakeBroadcast"});
    }

    void SettingsViewModel::WakeResult(hstring const& value)
    {
        if (m_wakeResult == value) return;
        m_wakeResult = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"WakeResult"});
    }

    void SettingsViewModel::CanCheckForUpdates(bool value)
    {
        if (m_canCheckForUpdates == value) return;
        m_canCheckForUpdates = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"CanCheckForUpdates"});
    }

    void SettingsViewModel::UpdateStatus(hstring const& value)
    {
        if (m_updateStatus == value) return;
        m_updateStatus = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UpdateStatus"});
    }

    void SettingsViewModel::UpdateInstallerLinkVisibility(Microsoft::UI::Xaml::Visibility value)
    {
        if (m_updateInstallerLinkVisibility == value) return;
        m_updateInstallerLinkVisibility = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UpdateInstallerLinkVisibility"});
    }

    void SettingsViewModel::UpdatePortableLinkVisibility(Microsoft::UI::Xaml::Visibility value)
    {
        if (m_updatePortableLinkVisibility == value) return;
        m_updatePortableLinkVisibility = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UpdatePortableLinkVisibility"});
    }

    void SettingsViewModel::UpdatePortableLinkUri(Windows::Foundation::Uri const& value)
    {
        if (m_updatePortableLinkUri == value) return;
        m_updatePortableLinkUri = value;
        m_propertyChanged(*this, Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{L"UpdatePortableLinkUri"});
    }
}
