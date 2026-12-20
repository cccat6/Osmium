module;
#include <windows.h>
module Osmium.Core.LocalizationService;

import std;
import winrt_base;
import winrt.Windows.Data.Xml.Dom;
import winrt.Windows.Foundation.Collections;
import winrt.Microsoft.Windows.ApplicationModel.Resources;
import winrt.Microsoft.Windows.Globalization;
import winrt.Windows.System.UserProfile;

namespace Osmium::Core
{
    namespace
    {
        using StringTable = std::map<std::wstring, std::wstring, std::less<>>;

        StringTable LoadEmbeddedStrings(wchar_t const* resourceName)
        {
            const HRSRC resource = FindResourceW(nullptr, resourceName, RT_RCDATA);
            if (!resource) throw std::runtime_error("Embedded localization resource was not found.");
            const DWORD size = SizeofResource(nullptr, resource);
            const HGLOBAL loaded = LoadResource(nullptr, resource);
            const char* bytes = loaded ? static_cast<char const*>(LockResource(loaded)) : nullptr;
            if (!bytes || !size || size > static_cast<DWORD>(std::numeric_limits<int>::max()))
                throw std::runtime_error("Embedded localization resource could not be loaded.");

            std::string_view xml(bytes, size);
            // LoadXml accepts UTF-16 text, so omit the UTF-8 declaration and BOM.
            const std::size_t root = xml.find("<root");
            if (root == std::string_view::npos) throw std::runtime_error("Invalid embedded localization resource.");
            xml.remove_prefix(root);
            const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, xml.data(), static_cast<int>(xml.size()), nullptr, 0);
            if (!length) throw std::runtime_error("Invalid UTF-8 in embedded localization resource.");
            std::wstring text(static_cast<std::size_t>(length), L'\0');
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, xml.data(), static_cast<int>(xml.size()), text.data(), length))
                throw std::runtime_error("Could not decode embedded localization resource.");

            using namespace ::winrt::Windows::Data::Xml::Dom;
            const XmlDocument document;
            document.LoadXml(::winrt::hstring{text});
            const IXmlNodeList entries = document.GetElementsByTagName(L"data");
            StringTable strings;
            for (std::uint32_t i = 0; i < entries.Length(); ++i)
            {
                const IXmlNode entry = entries.Item(i);
                const IXmlElement element = entry.as<IXmlElement>();
                for (IXmlNode child = entry.FirstChild(); child; child = child.NextSibling())
                {
                    if (child.NodeName() != L"value") continue;
                    strings.emplace(std::wstring(element.GetAttribute(L"name")),
                        std::wstring(child.as<IXmlNodeSerializer>().InnerText()));
                    break;
                }
            }
            return strings;
        }

        StringTable const& EmbeddedStrings(bool chinese)
        {
            if (chinese)
            {
                static const StringTable strings = LoadEmbeddedStrings(L"OSMIUM_STRINGS_ZH_CN");
                return strings;
            }
            static const StringTable strings = LoadEmbeddedStrings(L"OSMIUM_STRINGS_EN_US");
            return strings;
        }

        struct StringCache final
        {
            std::mutex m_mutex;
            std::map<std::wstring, std::wstring, std::less<>> m_strings;
            std::wstring m_language;
            std::uint64_t m_generation{};
        };

        StringCache& LocalizedStrings()
        {
            static StringCache cache;
            return cache;
        }

        void InvalidateLocalizedStrings(std::wstring_view language)
        {
            StringCache& cache = LocalizedStrings();
            const std::scoped_lock lock(cache.m_mutex);
            cache.m_language = language;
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
        const std::wstring resolved = ResolveUiLanguage(preferredLanguage);
        // The SDK rejects an empty override. In a fresh process, `auto` leaves it unset for MRT.
        if (preferredLanguage == L"en-US" || preferredLanguage == L"zh-CN")
            winrt::Microsoft::Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(winrt::hstring(preferredLanguage));
        InvalidateLocalizedStrings(resolved);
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
        InvalidateLocalizedStrings(resolved);
        return resolved;
    }

    std::wstring LocalizationService::ActiveLanguage()
    {
        StringCache& cache = LocalizedStrings();
        {
            const std::scoped_lock lock(cache.m_mutex);
            if (!cache.m_language.empty()) return cache.m_language;
        }
        return SystemResourceLanguage();
    }

    std::optional<std::wstring> LocalizationService::GetEmbeddedString(std::wstring_view key, std::wstring_view language)
    {
        const StringTable& strings = EmbeddedStrings(language.starts_with(L"zh"));
        const auto found = strings.find(key);
        return found == strings.end() ? std::nullopt : std::optional<std::wstring>{found->second};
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
            std::wstring value;
            try
            {
                using winrt::Microsoft::Windows::ApplicationModel::Resources::ResourceLoader;
                // The default MRT context matches the language selected for XAML x:Uid.
                ResourceLoader loader;
                value = loader.GetString(winrt::hstring(key));
            }
            catch (winrt::hresult_error const& error)
            {
                OutputDebugStringW(std::format(L"Osmium PRI lookup failed for '{}': {}\r\n", key, error.message().c_str()).c_str());
            }
            if (value.empty())
            {
                if (const std::optional<std::wstring> embedded = GetEmbeddedString(key, ActiveLanguage())) value = *embedded;
            }
            if (value.empty()) return std::wstring(key);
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
