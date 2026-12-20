export module Osmium.Core.ImageDownload;

import std;

export namespace Osmium::Core
{
    std::vector<std::uint8_t> DownloadImage(std::wstring_view url, std::size_t maxBytes, bool allowHttp,
        std::stop_token cancellation);
}
