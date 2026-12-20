export module Osmium.Core.DateTimeFormatting;

import std;
import winrt.Windows.Foundation;

export namespace Osmium::Core
{
    std::optional<::winrt::Windows::Foundation::DateTime> ParseIsoTimestamp(std::wstring_view text);
}
