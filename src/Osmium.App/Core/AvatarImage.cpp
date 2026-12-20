module;

#include <windows.h>

module Osmium.Core.AvatarImage;

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.Graphics.Imaging;
import winrt.Windows.Security.Cryptography;
import winrt.Windows.Storage;
import winrt.Windows.Storage.Streams;

namespace Osmium::Core
{
    namespace
    {
        constexpr std::uint32_t MaxDecodeDimension = 1600;
        constexpr std::uint32_t AvatarDimension = 128;
        constexpr std::uint64_t MaxAvatarBytes = 48 * 1024;

        std::vector<std::uint8_t> RenderAvatar(std::span<std::uint8_t const> pixels, int width, int height, AvatarCrop crop)
        {
            std::vector<std::uint8_t> result(AvatarDimension * AvatarDimension * 4);
            const int turns = ((crop.quarterTurns % 4) + 4) % 4;
            const double scale = std::max(crop.scale, 1e-6);
            const double step = AvatarCropSize / AvatarDimension;
            const int samples = std::clamp(static_cast<int>(std::ceil(step / scale)), 1, 6);
            const double weight = 1.0 / (samples * samples);
            const auto sample = [&](double x, double y, int channel)
            {
                x = std::clamp(x, 0.0, static_cast<double>(width - 1));
                y = std::clamp(y, 0.0, static_cast<double>(height - 1));
                const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
                const int x1 = std::min(x0 + 1, width - 1), y1 = std::min(y0 + 1, height - 1);
                const double fx = x - x0, fy = y - y0;
                const auto value = [&](int px, int py)
                {
                    const std::size_t index = (static_cast<std::size_t>(py) * width + px) * 4;
                    return static_cast<double>(std::min(255, pixels[index + channel] + 255 - pixels[index + 3]));
                };
                return (value(x0, y0) * (1 - fx) + value(x1, y0) * fx) * (1 - fy) +
                    (value(x0, y1) * (1 - fx) + value(x1, y1) * fx) * fy;
            };

            for (std::uint32_t y = 0; y < AvatarDimension; ++y)
            for (std::uint32_t x = 0; x < AvatarDimension; ++x)
            {
                std::array<double, 3> channels{};
                for (int sy = 0; sy < samples; ++sy)
                for (int sx = 0; sx < samples; ++sx)
                {
                    const double rx = (x + (sx + 0.5) / samples) * step - AvatarCropSize / 2 - crop.offsetX;
                    const double ry = (y + (sy + 0.5) / samples) * step - AvatarCropSize / 2 - crop.offsetY;
                    double bx = rx, by = ry;
                    switch (turns)
                    {
                    case 1: bx = ry; by = -rx; break;
                    case 2: bx = -rx; by = -ry; break;
                    case 3: bx = -ry; by = rx; break;
                    default: break;
                    }
                    const double px = bx / scale + width / 2.0 - 0.5;
                    const double py = by / scale + height / 2.0 - 0.5;
                    for (int channel = 0; channel < 3; ++channel) channels[channel] += sample(px, py, channel);
                }
                const std::size_t index = (static_cast<std::size_t>(y) * AvatarDimension + x) * 4;
                for (int channel = 0; channel < 3; ++channel)
                    result[index + channel] = static_cast<std::uint8_t>(std::clamp(std::round(channels[channel] * weight), 0.0, 255.0));
                result[index + 3] = 255;
            }
            return result;
        }
    }

    ::winrt::Windows::Foundation::IAsyncOperation<::winrt::Windows::Graphics::Imaging::SoftwareBitmap>
        LoadAvatarImageAsync(std::wstring path)
    {
        using namespace ::winrt::Windows::Graphics::Imaging;
        const ::winrt::Windows::Storage::StorageFile file =
            co_await ::winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(path);
        const ::winrt::Windows::Storage::Streams::IRandomAccessStreamWithContentType stream = co_await file.OpenReadAsync();
        const BitmapDecoder decoder = co_await BitmapDecoder::CreateAsync(stream);
        const std::uint32_t width = decoder.PixelWidth(), height = decoder.PixelHeight();
        if (!width || !height) throw ::winrt::hresult_invalid_argument();
        BitmapTransform transform;
        transform.InterpolationMode(BitmapInterpolationMode::Fant);
        const std::uint32_t maximum = std::max(width, height);
        if (maximum > MaxDecodeDimension)
        {
            const double scale = static_cast<double>(MaxDecodeDimension) / maximum;
            transform.ScaledWidth(std::max(1u, static_cast<std::uint32_t>(std::round(width * scale))));
            transform.ScaledHeight(std::max(1u, static_cast<std::uint32_t>(std::round(height * scale))));
        }
        co_return co_await decoder.GetSoftwareBitmapAsync(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Premultiplied,
            transform, ExifOrientationMode::RespectExifOrientation, ColorManagementMode::DoNotColorManage);
    }

    ::winrt::Windows::Foundation::IAsyncOperation<::winrt::hstring>
        EncodeAvatarImageAsync(::winrt::Windows::Graphics::Imaging::SoftwareBitmap bitmap, AvatarCrop crop)
    {
        using namespace ::winrt::Windows::Graphics::Imaging;
        using namespace ::winrt::Windows::Storage::Streams;
        const int width = bitmap.PixelWidth(), height = bitmap.PixelHeight();
        if (width <= 0 || height <= 0 || width > static_cast<int>(MaxDecodeDimension) ||
            height > static_cast<int>(MaxDecodeDimension) || bitmap.BitmapPixelFormat() != BitmapPixelFormat::Bgra8 ||
            bitmap.BitmapAlphaMode() != BitmapAlphaMode::Premultiplied || !std::isfinite(crop.scale) || crop.scale <= 0 ||
            !std::isfinite(crop.offsetX) || !std::isfinite(crop.offsetY))
            throw ::winrt::hresult_invalid_argument();

        const std::uint32_t size = static_cast<std::uint32_t>(width * height * 4);
        Buffer buffer{size};
        buffer.Length(size);
        bitmap.CopyToBuffer(buffer);
        std::vector<std::uint8_t> pixels(size);
        DataReader::FromBuffer(buffer).ReadBytes(pixels);
        buffer = nullptr;
        bitmap = nullptr;

        co_await ::winrt::resume_background();
        const std::vector<std::uint8_t> rendered = RenderAvatar(pixels, width, height, crop);
        for (const float quality : { 0.85f, 0.72f, 0.56f, 0.42f })
        {
            InMemoryRandomAccessStream stream;
            BitmapPropertySet properties;
            properties.Insert(L"ImageQuality", BitmapTypedValue(::winrt::box_value(quality),
                ::winrt::Windows::Foundation::PropertyType::Single));
            const BitmapEncoder encoder = co_await BitmapEncoder::CreateAsync(BitmapEncoder::JpegEncoderId(), stream, properties);
            encoder.SetPixelData(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Ignore, AvatarDimension, AvatarDimension,
                96, 96, ::winrt::array_view<std::uint8_t const>{rendered.data(), rendered.data() + rendered.size()});
            co_await encoder.FlushAsync();
            if (stream.Size() > MaxAvatarBytes) continue;
            const auto length = static_cast<std::uint32_t>(stream.Size());
            DataReader reader{stream.GetInputStreamAt(0)};
            co_await reader.LoadAsync(length);
            const ::winrt::hstring encoded =
                ::winrt::Windows::Security::Cryptography::CryptographicBuffer::EncodeToBase64String(reader.ReadBuffer(length));
            co_return ::winrt::hstring{std::wstring(L"data:image/jpeg;base64,") + std::wstring(encoded)};
        }
        throw ::winrt::hresult_invalid_argument();
    }
}
