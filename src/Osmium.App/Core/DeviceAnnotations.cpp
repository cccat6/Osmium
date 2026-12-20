module Osmium.Core.DeviceAnnotations;
import std;

namespace Osmium::Core
{
    namespace
    {
        bool IsNoteWhitespace(wchar_t ch) noexcept
        {
            return (ch >= L'\t' && ch <= L'\r') || ch == L' ' || ch == 0x85 || ch == 0xA0 ||
                ch == 0x1680 || (ch >= 0x2000 && ch <= 0x200A) || ch == 0x2028 || ch == 0x2029 ||
                ch == 0x202F || ch == 0x205F || ch == 0x3000;
        }
    }

    std::optional<std::wstring> NormalizeDeviceNote(std::wstring_view note)
    {
        while (!note.empty() && IsNoteWhitespace(note.front())) note.remove_prefix(1);
        while (!note.empty() && IsNoteWhitespace(note.back())) note.remove_suffix(1);
        std::wstring normalized;
        normalized.reserve(note.size());
        std::size_t characters{};
        for (std::size_t i = 0; i < note.size(); ++i)
        {
            wchar_t ch = note[i];
            if (ch == L'\r')
            {
                if (i + 1 < note.size() && note[i + 1] == L'\n') ++i;
                ch = L'\n';
            }
            if (ch >= 0xD800 && ch <= 0xDBFF)
            {
                if (i + 1 >= note.size() || note[i + 1] < 0xDC00 || note[i + 1] > 0xDFFF) return std::nullopt;
                if (++characters > DeviceNoteLimit) return std::nullopt;
                normalized.push_back(ch);
                normalized.push_back(note[++i]);
                continue;
            }
            if ((ch >= 0xDC00 && ch <= 0xDFFF) || ++characters > DeviceNoteLimit) return std::nullopt;
            normalized.push_back(ch);
        }
        return normalized;
    }

    bool IsDeviceTagColor(std::wstring_view color) noexcept
    {
        return std::ranges::find(DeviceTagColors, color) != DeviceTagColors.end();
    }
}
