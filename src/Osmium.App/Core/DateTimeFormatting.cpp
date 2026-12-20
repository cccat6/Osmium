module Osmium.Core.DateTimeFormatting;

import std;
import winrt_base;
import winrt.Windows.Foundation;

namespace Osmium::Core
{
    std::optional<winrt::Windows::Foundation::DateTime> ParseIsoTimestamp(std::wstring_view text)
    {
        // Parse the ISO-8601 DateTimeOffset strings written by System.Text.Json, including their UTC offset.
        // The conversion to WinRT DateTime stores one UTC instant rather than a locale-dependent wall time.
        const auto digits = [text](std::size_t offset, std::size_t count) -> std::optional<int>
        {
            if (offset + count > text.size()) return std::nullopt;
            int value{};
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto ch = text[offset + i];
                if (ch < L'0' || ch > L'9') return std::nullopt;
                value = value * 10 + static_cast<int>(ch - L'0');
            }
            return value;
        };
        if (text.size() < 19 || text[4] != L'-' || text[7] != L'-' ||
            (text[10] != L'T' && text[10] != L't') || text[13] != L':' || text[16] != L':')
            return std::nullopt;

        const auto year = digits(0, 4);
        const auto month = digits(5, 2);
        const auto day = digits(8, 2);
        const auto hour = digits(11, 2);
        const auto minute = digits(14, 2);
        const auto second = digits(17, 2);
        if (!year || !month || !day || !hour || !minute || !second || *year < 1 || *hour > 23 || *minute > 59 || *second > 59)
            return std::nullopt;

        const std::chrono::year_month_day date{std::chrono::year{*year}, std::chrono::month{static_cast<unsigned>(*month)},
                                               std::chrono::day{static_cast<unsigned>(*day)}};
        if (!date.ok()) return std::nullopt;

        std::size_t position = 19;
        std::int64_t fractionalNanoseconds{};
        if (position < text.size() && text[position] == L'.')
        {
            ++position;
            std::size_t fractionalDigits{};
            while (position < text.size() && text[position] >= L'0' && text[position] <= L'9')
            {
                if (fractionalDigits == 9) return std::nullopt;
                fractionalNanoseconds = fractionalNanoseconds * 10 + (text[position] - L'0');
                ++fractionalDigits;
                ++position;
            }
            if (fractionalDigits == 0) return std::nullopt;
            while (fractionalDigits++ < 9) fractionalNanoseconds *= 10;
        }

        int offsetMinutes{};
        if (position < text.size() && (text[position] == L'Z' || text[position] == L'z'))
            ++position;
        else if (position < text.size() && (text[position] == L'+' || text[position] == L'-'))
        {
            const int sign = text[position] == L'+' ? 1 : -1;
            const auto offsetHours = digits(position + 1, 2);
            if (!offsetHours || position + 6 > text.size() || text[position + 3] != L':') return std::nullopt;
            const auto offsetRemainder = digits(position + 4, 2);
            if (!offsetRemainder || *offsetHours > 23 || *offsetRemainder > 59) return std::nullopt;
            offsetMinutes = sign * (*offsetHours * 60 + *offsetRemainder);
            position += 6;
        }
        if (position != text.size()) return std::nullopt;

        // Keep the date at second precision until conversion to WinRT's 100 ns ticks.
        // A nanosecond time_point cannot represent the full ISO year range.
        const auto utc = std::chrono::sys_days{date} + std::chrono::hours{*hour} + std::chrono::minutes{*minute} +
            std::chrono::seconds{*second} - std::chrono::minutes{offsetMinutes};
        const auto value = winrt::clock::from_sys(utc) +
            std::chrono::duration_cast<winrt::clock::duration>(std::chrono::nanoseconds{fractionalNanoseconds});
        return winrt::Windows::Foundation::DateTime{
            std::chrono::duration_cast<winrt::clock::duration>(value.time_since_epoch())};
    }
}
