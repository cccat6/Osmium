export module Osmium.UI.Xaml.Services.ByteSizeFormatter;

import std;

export namespace Osmium::UI::Xaml::Services
{
    inline std::wstring FormatByteSize(std::uintmax_t bytes)
    {
        constexpr std::uintmax_t kilobyte = 1024;
        constexpr std::uintmax_t megabyte = kilobyte * 1024;
        constexpr std::uintmax_t gigabyte = megabyte * 1024;
        if (bytes < kilobyte) return std::format(L"{} B", bytes);
        if (bytes < megabyte) return std::format(L"{:.1f} KB", static_cast<double>(bytes) / 1024.0);
        if (bytes < gigabyte) return std::format(L"{:.2f} MB", static_cast<double>(bytes) / 1048576.0);
        return std::format(L"{:.2f} GB", static_cast<double>(bytes) / 1073741824.0);
    }
}
