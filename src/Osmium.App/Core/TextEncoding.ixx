export module Osmium.Core.TextEncoding;

import std;

export namespace Osmium::Core
{
    std::wstring DecodeUtf8(std::span<char const> bytes);
}
