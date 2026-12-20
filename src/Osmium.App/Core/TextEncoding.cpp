module;

#include <windows.h>

module Osmium.Core.TextEncoding;

import std;

namespace Osmium::Core
{
    std::wstring DecodeUtf8(std::span<char const> bytes)
    {
        const std::span<char const>::iterator end = std::ranges::find(bytes, '\0');
        const std::size_t length = static_cast<std::size_t>(end - bytes.begin());
        if (!length) return {};
        if (length > static_cast<std::size_t>((std::numeric_limits<int>::max)()))
            throw std::length_error("UTF-8 text is too long");
        const int count = static_cast<int>(length);
        const int required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), count, nullptr, 0);
        if (!required) return std::wstring(bytes.begin(), end);
        std::wstring result(static_cast<std::size_t>(required), L'\0');
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), count, result.data(), required))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
        return result;
    }
}
