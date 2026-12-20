export module Osmium.Core.DeviceAnnotations;

import std;

export namespace Osmium::Core
{
    inline constexpr std::size_t DeviceNoteLimit = 160;

    inline constexpr std::array<std::wstring_view, 6> DeviceTagColors{
        L"", L"blue", L"green", L"orange", L"red", L"purple"};

    std::optional<std::wstring> NormalizeDeviceNote(std::wstring_view note);
    bool IsDeviceTagColor(std::wstring_view color) noexcept;
}
