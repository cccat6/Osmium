module;

#include <windows.h>

module Osmium.Core.WindowBackground;

import std;
import winrt_base;
import winrt.Windows.Graphics.Imaging;
import winrt.Windows.Storage.Streams;
import Osmium.Core.WindowsWallpaper;
import Osmium.Core.DpapiStorage;
import Osmium.Core.ImageDownload;

namespace Osmium::Core
{
    namespace
    {
        constexpr std::size_t MaxImageBytes = 64 * 1024 * 1024;

        std::vector<std::uint8_t> ReadImage(std::filesystem::path const& path)
        {
            std::error_code error;
            const std::uintmax_t size = std::filesystem::file_size(path, error);
            if (error || !size || size > MaxImageBytes) return {};
            std::ifstream input(path, std::ios::binary);
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
            if (!input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) return {};
            return bytes;
        }

        struct HueGroup final
        {
            int count{}, flat{};
            double red{}, green{}, blue{}, weight{}, saturation{};

            bool IsFill(double coverage) const noexcept
            {
                return coverage >= 0.65 || (coverage >= 0.35 && saturation < 0.22 * count) ||
                    (coverage >= 0.45 && flat >= 0.35 * count) || (coverage >= 0.30 && flat >= 0.55 * count);
            }
        };

        struct Hsl final { double hue{}, saturation{}, lightness{}; };

        Hsl ToHsl(double red, double green, double blue)
        {
            red /= 255; green /= 255; blue /= 255;
            const double high = std::max({red, green, blue}), low = std::min({red, green, blue});
            const double delta = high - low, light = (high + low) / 2;
            if (delta == 0) return {0, 0, light};
            double hue = high == red ? (green - blue) / delta :
                high == green ? (blue - red) / delta + 2 : (red - green) / delta + 4;
            if (hue < 0) hue += 6;
            return {hue * 60, delta / (1 - std::abs(2 * light - 1)), light};
        }

        std::uint32_t GroupAccent(HueGroup const& group)
        {
            const Hsl hsl = ToHsl(std::nearbyint(group.red / group.weight), std::nearbyint(group.green / group.weight),
                std::nearbyint(group.blue / group.weight));
            const double saturation = std::clamp(hsl.saturation * 1.1 + 0.1, 0.42, 0.82);
            const double lightness = std::clamp(hsl.lightness, 0.38, 0.66);
            const auto channel = [&](double offset)
            {
                const double k = std::fmod(hsl.hue / 30 + offset, 12.0);
                const double wave = std::clamp(std::min(k - 3, 9 - k), -1.0, 1.0);
                return static_cast<std::uint32_t>(std::nearbyint(255 * (lightness -
                    saturation * std::min(lightness, 1 - lightness) * wave)));
            };
            return 0xff000000u | (channel(0) << 16) | (channel(8) << 8) | channel(4);
        }

        void AnalyzeImage(std::span<std::uint8_t const> png, WindowBackground& result)
        {
            using namespace winrt::Windows::Graphics::Imaging;
            using namespace winrt::Windows::Storage::Streams;
            InMemoryRandomAccessStream stream;
            DataWriter writer(stream.GetOutputStreamAt(0));
            writer.WriteBytes(winrt::array_view<std::uint8_t const>{png.data(), png.data() + png.size()});
            writer.StoreAsync().get();
            writer.DetachStream();
            stream.FlushAsync().get();
            stream.Seek(0);
            const BitmapDecoder decoder = BitmapDecoder::CreateAsync(stream).get();
            const std::uint32_t width = decoder.OrientedPixelWidth(), height = decoder.OrientedPixelHeight();
            if (!width || !height || width > 4096 || height > 4096 ||
                static_cast<std::uint64_t>(width) * height > 9000000) return;
            // Sample the decoded pixels on the same grid as the C# client. Resizing first blends
            // neighboring colors and can remove small accents before they are ranked.
            const std::uint32_t w = width, h = height;
            const std::uint32_t stride = (std::max(w, h) + 159) / 160;
            BitmapTransform transform;
            const bool swapped = decoder.PixelWidth() != width && decoder.PixelWidth() == height;
            transform.ScaledWidth(swapped ? h : w);
            transform.ScaledHeight(swapped ? w : h);
            transform.InterpolationMode(BitmapInterpolationMode::Linear);
            const PixelDataProvider pixels = decoder.GetPixelDataAsync(BitmapPixelFormat::Bgra8,
                BitmapAlphaMode::Premultiplied, transform, ExifOrientationMode::RespectExifOrientation,
                ColorManagementMode::DoNotColorManage).get();
            const winrt::com_array<std::uint8_t> data = pixels.DetachPixelData();
            if (data.size() != static_cast<std::size_t>(w) * h * 4) return;
            std::array<HueGroup, 18> groups{};
            double light{};
            std::size_t samples{};
            for (std::uint32_t y = 0; y < h; y += stride)
            for (std::uint32_t x = 0; x < w; x += stride)
            {
                const std::size_t i = (static_cast<std::size_t>(y) * w + x) * 4;
                if (data[i + 3] < 128) continue;
                const int alpha = data[i + 3];
                const int red = std::min(255, (data[i + 2] * 255 + alpha / 2) / alpha);
                const int green = std::min(255, (data[i + 1] * 255 + alpha / 2) / alpha);
                const int blue = std::min(255, (data[i] * 255 + alpha / 2) / alpha);
                light += (0.0722 * blue + 0.7152 * green + 0.2126 * red) / 255;
                ++samples;
                const Hsl hsl = ToHsl(red, green, blue);
                if (hsl.saturation < 0.1) continue;
                HueGroup& group = groups[static_cast<std::size_t>(std::min(17, static_cast<int>(hsl.hue / 20)))];
                const double t = std::clamp((hsl.saturation - 0.1) / 0.4, 0.0, 1.0);
                const double quality = 1 - 0.65 * std::pow(std::abs(2 * hsl.lightness - 1), 2.2);
                const double weight = std::max(0.001, t * t * (3 - 2 * t) * quality);
                ++group.count;
                group.weight += weight;
                group.red += red * weight; group.green += green * weight; group.blue += blue * weight;
                group.saturation += hsl.saturation;
                int difference{}, neighbors{};
                const auto compare = [&](std::size_t other)
                {
                    if (data[other + 3] < 128) return;
                    difference += std::abs(data[i] - data[other]) + std::abs(data[i + 1] - data[other + 1]) +
                        std::abs(data[i + 2] - data[other + 2]);
                    ++neighbors;
                };
                if (x + stride < w) compare(i + static_cast<std::size_t>(stride) * 4);
                if (y + stride < h) compare(i + static_cast<std::size_t>(stride) * w * 4);
                if (neighbors && difference <= 32 * neighbors) ++group.flat;
            }
            result.brightness = samples ? std::clamp(light / static_cast<double>(samples), 0.0, 1.0) : 0.5;
            if (!samples) return;
            const HueGroup* best = nullptr;
            double bestScore{}, fillCoverage{};
            for (const HueGroup& group : groups)
            {
                if (group.count < std::max(2.0, static_cast<double>(samples) * 0.004)) continue;
                const double share = static_cast<double>(group.count) / static_cast<double>(samples);
                if (group.IsFill(share)) fillCoverage += share;
                const double score = std::pow(share, 0.85) * group.weight / group.count;
                if (score > bestScore) { best = &group; bestScore = score; }
            }
            if (!best) return;
            if (best->IsFill(static_cast<double>(best->count) / static_cast<double>(samples)) && fillCoverage <= 0.85)
            {
                double alternativeScore{};
                for (const HueGroup& group : groups)
                {
                    if (group.count < std::max(2.0, static_cast<double>(samples) * 0.004)) continue;
                    const double share = static_cast<double>(group.count) / static_cast<double>(samples);
                    const double score = std::pow(share, 0.85) * group.weight / group.count;
                    if (!group.IsFill(share) && share >= 0.03 && score >= bestScore * 0.30 && score > alternativeScore)
                    {
                        best = &group;
                        alternativeScore = score;
                    }
                }
            }
            result.accent = GroupAccent(*best);
        }
    }

    WindowBackgroundStore::WindowBackgroundStore(std::filesystem::path dataDirectory)
        : m_path(dataDirectory / L"window-background.png"), m_legacyPath(std::move(dataDirectory) / L"window-background.img")
    {
    }

    bool WindowBackgroundStore::Exists() const noexcept
    {
        std::error_code error;
        if (std::filesystem::is_regular_file(m_path, error)) return true;
        error.clear();
        return std::filesystem::is_regular_file(m_legacyPath, error);
    }

    WindowBackground WindowBackgroundStore::Load() const
    {
        WindowBackground result;
        std::error_code error;
        if (std::filesystem::is_regular_file(m_path, error)) result.png = ReadImage(m_path);
        else
        {
            // The C# client stores the original image as .img, which may not be a PNG.
            const std::vector<std::uint8_t> source = ReadImage(m_legacyPath);
            if (!source.empty()) result.png = WindowsWallpaper::DecodeWindowBackgroundPng(source);
        }
        if (!result.png.empty()) AnalyzeImage(result.png, result);
        return result;
    }

    WindowBackground WindowBackgroundStore::Save(std::span<std::uint8_t const> bytes, std::stop_token cancellation) const
    {
        if (bytes.empty() || cancellation.stop_requested()) return {};
        WindowBackground result;
        result.png = WindowsWallpaper::DecodeWindowBackgroundPng(bytes);
        if (result.png.empty() || cancellation.stop_requested()) return {};
        AnalyzeImage(result.png, result);
        if (cancellation.stop_requested()) return {};
        DpapiStorage::WriteBytesAtomic(m_path, std::as_bytes(std::span(result.png)));
        return result;
    }

    WindowBackground WindowBackgroundStore::ImportFile(std::filesystem::path const& source, std::stop_token cancellation) const
    {
        const std::vector<std::uint8_t> bytes = ReadImage(source);
        return Save(bytes, cancellation);
    }

    WindowBackground WindowBackgroundStore::ImportUrl(std::wstring_view url, std::stop_token cancellation) const
    {
        const std::vector<std::uint8_t> bytes = DownloadImage(url, MaxImageBytes, true, cancellation);
        return Save(bytes, cancellation);
    }

    void WindowBackgroundStore::Remove() const
    {
        // Remove the fallback first so a failed deletion cannot restore an older image on the next load.
        std::filesystem::remove(m_legacyPath);
        std::filesystem::remove(m_path);
    }
}
