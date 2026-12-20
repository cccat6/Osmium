module;

#include <windows.h>

module Osmium.UI.Shell.TrimmedToolTipController;

import std;
import winrt_base;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;

namespace Osmium::UI::Shell
{
    TrimmedToolTipController::~TrimmedToolTipController()
    {
        Disable();
    }

    void TrimmedToolTipController::Enable(winrt::Microsoft::UI::Xaml::Controls::TextBlock const& textBlock)
    {
        if (m_textBlock == textBlock) return;
        Disable();
        if (!textBlock) return;
        m_textBlock = textBlock;
        m_textChangedToken = m_textBlock.RegisterPropertyChangedCallback(
            winrt::Microsoft::UI::Xaml::Controls::TextBlock::TextProperty(),
            [this](auto&&, auto&&)
            {
                Update();
            });
        m_loaded = m_textBlock.Loaded(winrt::auto_revoke, [this](auto&&, auto&&) { Update(); });
        m_trimmedChanged = m_textBlock.IsTextTrimmedChanged(winrt::auto_revoke,
            [this](winrt::Microsoft::UI::Xaml::Controls::TextBlock const&,
                winrt::Microsoft::UI::Xaml::Controls::IsTextTrimmedChangedEventArgs const&) { Update(); });
        Update();
    }

    void TrimmedToolTipController::Disable() noexcept
    {
        m_loaded.revoke();
        m_trimmedChanged.revoke();
        if (m_textBlock)
        {
            try
            {
                if (m_textChangedToken) m_textBlock.UnregisterPropertyChangedCallback(
                    winrt::Microsoft::UI::Xaml::Controls::TextBlock::TextProperty(), m_textChangedToken);
            }
            catch (const winrt::hresult_error&) {}
            try { winrt::Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(m_textBlock, nullptr); }
            catch (const winrt::hresult_error&) {}
        }
        m_textChangedToken = 0;
        m_textBlock = nullptr;
    }

    void TrimmedToolTipController::Update()
    {
        if (!m_textBlock || !m_textBlock.IsLoaded() || m_textBlock.Text().empty())
        {
            if (m_textBlock) winrt::Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(m_textBlock, nullptr);
            return;
        }
        winrt::Microsoft::UI::Xaml::Controls::ToolTipService::SetToolTip(m_textBlock,
                                                                         m_textBlock.IsTextTrimmed() ? winrt::box_value(m_textBlock.Text()) : nullptr);
    }
}
