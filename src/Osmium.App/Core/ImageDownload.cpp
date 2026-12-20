module;

#include <windows.h>
#include <winhttp.h>

module Osmium.Core.ImageDownload;

import std;
import winrt_base;
import winrt.Windows.Foundation;

namespace Osmium::Core
{
    namespace
    {
        struct HttpHandleCloser final
        {
            void operator()(void* handle) const noexcept { if (handle) WinHttpCloseHandle(handle); }
        };
        using HttpHandle = std::unique_ptr<void, HttpHandleCloser>;

        bool SafeImageUri(winrt::Windows::Foundation::Uri const& uri, bool allowHttp)
        {
            return uri && (uri.SchemeName() == L"https" || (allowHttp && uri.SchemeName() == L"http")) && !uri.Host().empty() &&
                uri.UserName().empty() && uri.Password().empty() && uri.AbsoluteUri().size() <= 4096;
        }

    }

    std::vector<std::uint8_t> DownloadImage(std::wstring_view url, std::size_t maxBytes, bool allowHttp, std::stop_token cancellation)
    {
        if (url.empty() || url.size() > 4096 || cancellation.stop_requested()) return {};
        winrt::Windows::Foundation::Uri uri{winrt::hstring(url)};
        const HttpHandle session(WinHttpOpen(L"Osmium-Images", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!session) return {};
        if (!WinHttpSetTimeouts(session.get(), 5000, 10000, 10000, 15000)) return {};
        for (int redirects = 0; redirects <= 3 && !cancellation.stop_requested(); ++redirects)
        {
            if (!SafeImageUri(uri, allowHttp)) return {};
            std::wstring address(uri.AbsoluteUri());
            if (const std::size_t fragment = address.find(L'#'); fragment != std::wstring::npos) address.resize(fragment);
            URL_COMPONENTS parts{};
            parts.dwStructSize = sizeof(parts);
            parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
            if (!WinHttpCrackUrl(address.c_str(), static_cast<DWORD>(address.size()), 0, &parts) ||
                (parts.nScheme != INTERNET_SCHEME_HTTPS && !(allowHttp && parts.nScheme == INTERNET_SCHEME_HTTP))) return {};
            const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
            std::wstring path = parts.dwUrlPathLength ? std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) : L"/";
            if (parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
            const HttpHandle connection(WinHttpConnect(session.get(), host.c_str(), parts.nPort, 0));
            if (!connection) return {};
            const HttpHandle request(WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr,
                WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0));
            if (!request) return {};
            DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
            DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
            if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy)) ||
                !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) ||
                !WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
                !WinHttpReceiveResponse(request.get(), nullptr)) return {};
            DWORD status{}, size = sizeof(status);
            if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) return {};
            if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308)
            {
                size = 0;
                WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                    nullptr, &size, WINHTTP_NO_HEADER_INDEX);
                if (!size || size > 4096 * sizeof(wchar_t)) return {};
                std::wstring location(size / sizeof(wchar_t), L'\0');
                if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                    location.data(), &size, WINHTTP_NO_HEADER_INDEX)) return {};
                location.resize(size / sizeof(wchar_t));
                if (!location.empty() && location.back() == L'\0') location.pop_back();
                uri = uri.CombineUri(winrt::hstring(location));
                continue;
            }
            if (status < 200 || status >= 300) return {};
            std::vector<std::uint8_t> bytes;
            std::array<std::uint8_t, 16384> buffer{};
            while (!cancellation.stop_requested())
            {
                DWORD read{};
                if (!WinHttpReadData(request.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &read)) return {};
                if (!read) return bytes;
                if (bytes.size() + read > maxBytes) return {};
                bytes.insert(bytes.end(), buffer.begin(), buffer.begin() + read);
            }
        }
        return {};
    }

}
