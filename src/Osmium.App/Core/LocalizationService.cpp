module;
#include <windows.h>
module Osmium.Core.LocalizationService;

import std;
import winrt.Windows.Foundation.Collections;
import winrt.Microsoft.Windows.ApplicationModel.Resources;
import winrt.Microsoft.Windows.Globalization;
import winrt.Windows.System.UserProfile;

namespace Osmium::Core
{
    namespace
    {
        struct StringCache final
        {
            std::mutex m_mutex;
            std::map<std::wstring, std::wstring, std::less<>> m_strings;
            std::uint64_t m_generation{};
        };

        StringCache& LocalizedStrings()
        {
            static StringCache cache;
            return cache;
        }

        void InvalidateLocalizedStrings()
        {
            StringCache& cache = LocalizedStrings();
            const std::scoped_lock lock(cache.m_mutex);
            cache.m_strings.clear();
            ++cache.m_generation;
        }

        std::wstring SystemResourceLanguage()
        {
            const auto languages = winrt::Windows::System::UserProfile::GlobalizationPreferences::Languages();
            // The embedded shell shares the app's two locales; this reports its best supported system choice without
            // setting a process override or changing MRT's own qualifier fallback.
            // 内嵌终端只带中英文；这里只给它选匹配语言，不改 MRT 的自动资源选择。
            for (auto const& language : languages)
            {
                if (language.size() < 2) continue;
                const auto first = language[0] | 0x20;
                const auto second = language[1] | 0x20;
                if (first == L'z' && second == L'h') return L"zh-CN";
                if (first == L'e' && second == L'n') return L"en-US";
            }
            return L"en-US";
        }
    }

    void LocalizationService::InitializeUiLanguage(std::wstring_view preferredLanguage)
    {
        if (preferredLanguage != L"en-US" && preferredLanguage != L"zh-CN") return;

        // The override is process-local in an unpackaged app, so explicit choices are restored before XAML starts.
        // `auto` is represented by leaving the fresh process override unset; the SDK setter rejects an empty tag.
        // 非打包应用每次启动都是新进程；`auto` 保持默认空 override，让 MRT 按系统语言顺序选择资源。
        winrt::Microsoft::Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(winrt::hstring(preferredLanguage));
        InvalidateLocalizedStrings();
    }

    std::wstring LocalizationService::ResolveUiLanguage(std::wstring_view preferredLanguage)
    {
        return preferredLanguage == L"en-US" || preferredLanguage == L"zh-CN"
            ? std::wstring(preferredLanguage) : SystemResourceLanguage();
    }

    std::wstring LocalizationService::ApplyUiLanguage(std::wstring_view preferredLanguage)
    {
        const std::wstring resolved = ResolveUiLanguage(preferredLanguage);
        winrt::Microsoft::Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(winrt::hstring(resolved));
        InvalidateLocalizedStrings();
        return resolved;
    }

    std::wstring LocalizationService::ActiveLanguage()
    {
        const auto language = winrt::Microsoft::Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride();
        return language.empty() ? SystemResourceLanguage() : std::wstring(language);
    }

    std::wstring LocalizationService::GetString(std::wstring_view key) noexcept
    {
        try
        {
            StringCache& cache = LocalizedStrings();
            std::uint64_t generation;
            {
                const std::scoped_lock lock(cache.m_mutex);
                const auto found = cache.m_strings.find(key);
                if (found != cache.m_strings.end()) return found->second;
                generation = cache.m_generation;
            }
            using winrt::Microsoft::Windows::ApplicationModel::Resources::ResourceLoader;
            // Use MRT Core's default resource context, matching the language and PRI selection used by XAML x:Uid.
            // 默认 ResourceLoader 与 XAML 的 x:Uid 共享资源选择规则，避免代码字符串和控件语言分叉。
            ResourceLoader loader;
            std::wstring value(loader.GetString(winrt::hstring(key)));
            {
                const std::scoped_lock lock(cache.m_mutex);
                if (generation == cache.m_generation) cache.m_strings.try_emplace(std::wstring(key), value);
            }
            return value;
        }
        catch (winrt::hresult_error const& error)
        {
            OutputDebugStringW(std::format(L"Osmium resource lookup failed for '{}': 0x{:08X} {}\r\n",
                                           key, static_cast<std::uint32_t>(error.code().value), error.message().c_str()).c_str());
        }
        catch (...)
        {
            OutputDebugStringW(std::format(L"Osmium resource lookup failed for '{}': unexpected exception\r\n", key).c_str());
        }
        return std::wstring(key);
    }

    std::wstring LocalizationService::FormatText(std::wstring_view text, std::span<std::wstring const> arguments)
    {
        std::wstring value;
        value.reserve(text.size());
        for (std::size_t position = 0; position < text.size();)
        {
            const wchar_t character = text[position];
            if ((character == L'{' || character == L'}') && position + 1 < text.size() && text[position + 1] == character)
            {
                value.push_back(character);
                position += 2;
                continue;
            }
            if (character == L'{')
            {
                std::size_t end = position + 1;
                std::size_t index = 0;
                bool valid = true;
                while (end < text.size() && text[end] >= L'0' && text[end] <= L'9')
                {
                    const std::size_t digit = static_cast<std::size_t>(text[end] - L'0');
                    if (index > (std::numeric_limits<std::size_t>::max() - digit) / 10) valid = false;
                    if (valid) index = index * 10 + digit;
                    ++end;
                }
                if (end > position + 1 && end < text.size() && text[end] == L'}')
                {
                    // Inserted arguments are data and must never be scanned as format text.
                    if (valid && index < arguments.size()) value.append(arguments[index]);
                    else value.append(text.substr(position, end - position + 1));
                    position = end + 1;
                    continue;
                }
            }
            value.push_back(character);
            ++position;
        }
        return value;
    }

    std::wstring LocalizationService::Format(std::wstring_view key, std::span<std::wstring const> arguments) noexcept
    {
        try { return FormatText(GetString(key), arguments); }
        catch (...)
        {
            return std::wstring(key);
        }
    }

}
