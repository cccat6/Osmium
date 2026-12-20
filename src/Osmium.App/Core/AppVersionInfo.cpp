module;

#include <windows.h>

#if __has_include("OsmiumGitBuildInfo.g.h")
#include "OsmiumGitBuildInfo.g.h"
#endif

module Osmium.Core.AppVersionInfo;
import std;

#ifndef OSMIUM_VERSION
#define OSMIUM_VERSION L"1.4.0.0"
#endif
#ifndef OSMIUM_GIT_BRANCH
#define OSMIUM_GIT_BRANCH L"unknown"
#endif
#ifndef OSMIUM_GIT_COMMIT_HASH
#define OSMIUM_GIT_COMMIT_HASH L"unknown"
#endif

namespace Osmium::Core
{
    std::wstring FourPartVersion::ToString() const
    {
        return std::to_wstring(major) + L"." + std::to_wstring(minor) + L"." +
            std::to_wstring(build) + L"." + std::to_wstring(revision);
    }

    std::wstring AppVersionInfo::Current()
    {
        const auto parsed = ParseFourPart(OSMIUM_VERSION);
        return parsed ? parsed->ToString() : std::wstring(MinimumSupported);
    }

    std::wstring AppVersionInfo::GitBranch()
    {
        return OSMIUM_GIT_BRANCH;
    }

    std::wstring AppVersionInfo::GitCommitHash()
    {
        return OSMIUM_GIT_COMMIT_HASH;
    }

    std::wstring AppVersionInfo::BuildIdentifier()
    {
        auto branch = GitBranch();
        auto commit = GitCommitHash();
        const auto unknown = [](std::wstring const& value)
        {
            std::wstring folded(value);
            std::transform(folded.begin(), folded.end(), folded.begin(),
                [](wchar_t character) { return static_cast<wchar_t>(std::towlower(character)); });
            return folded.empty() || folded == L"unknown";
        };
        const bool hasBranch = !unknown(branch);
        const bool hasCommit = !unknown(commit);
        if (hasBranch && hasCommit) return branch + L"@" + commit;
        if (hasBranch) return branch;
        if (hasCommit) return commit;
        return L"unknown";
    }

    std::optional<FourPartVersion> AppVersionInfo::ParseFourPart(std::wstring_view raw)
    {
        const auto trim = [](std::wstring_view value)
        {
            while (!value.empty() && std::iswspace(value.front())) value.remove_prefix(1);
            while (!value.empty() && std::iswspace(value.back())) value.remove_suffix(1);
            return value;
        };

        raw = trim(raw);
        while (!raw.empty() && (raw.front() == L'v' || raw.front() == L'V')) raw.remove_prefix(1);
        raw = trim(raw.substr(0, raw.find_first_of(L"+-")));

        std::array<int, 4> fields{};
        std::size_t count = 0;
        while (!raw.empty())
        {
            if (count == fields.size()) return std::nullopt;
            const std::size_t separator = raw.find(L'.');
            const std::wstring_view token = trim(raw.substr(0, separator));
            if (token.empty()) return std::nullopt;
            int value = 0;
            for (wchar_t ch : token)
            {
                if (ch < L'0' || ch > L'9') return std::nullopt;
                if (value > 214748364 || (value == 214748364 && ch > L'7')) return std::nullopt;
                value = value * 10 + static_cast<int>(ch - L'0');
            }
            fields[count++] = value;
            if (separator == std::wstring_view::npos) break;
            if (separator + 1 == raw.size()) return std::nullopt;
            raw.remove_prefix(separator + 1);
        }
        // System.Version requires at least major and minor components.
        if (count < 2) return std::nullopt;
        return FourPartVersion{fields[0], fields[1], fields[2], fields[3]};
    }

    bool AppVersionInfo::IsVersionSupported(std::wstring_view raw)
    {
        const auto version = ParseFourPart(raw);
        const auto minimum = ParseFourPart(MinimumSupported);
        return version && minimum && *version >= *minimum;
    }
}
