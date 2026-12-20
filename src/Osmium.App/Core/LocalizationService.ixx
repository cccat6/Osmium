export module Osmium.Core.LocalizationService;

import std;

export namespace Osmium::Core
{
    class LocalizationService final
    {
    public:
        static void InitializeUiLanguage(std::wstring_view preferredLanguage);
        static std::wstring ResolveUiLanguage(std::wstring_view preferredLanguage);
        static std::wstring ApplyUiLanguage(std::wstring_view preferredLanguage);
        static std::wstring ActiveLanguage();
        static std::wstring GetString(std::wstring_view key) noexcept;
        static std::optional<std::wstring> GetEmbeddedString(std::wstring_view key, std::wstring_view language);
        // Replaces numbered fields once. Double braces represent literal braces.
        static std::wstring FormatText(std::wstring_view text, std::span<std::wstring const> arguments);
        static std::wstring Format(std::wstring_view key, std::span<std::wstring const> arguments) noexcept;
    };
}
