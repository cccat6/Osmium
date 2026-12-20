export module Osmium.Core.AvatarImage;

import std;
import winrt_base;
import winrt.Windows.Foundation;
import winrt.Windows.Graphics.Imaging;

export namespace Osmium::Core
{
    inline constexpr double AvatarViewportSize = 320.0;
    inline constexpr double AvatarCropSize = 240.0;

    struct AvatarCrop
    {
        int quarterTurns{};
        double scale{1};
        double offsetX{};
        double offsetY{};
    };

    ::winrt::Windows::Foundation::IAsyncOperation<::winrt::Windows::Graphics::Imaging::SoftwareBitmap>
        LoadAvatarImageAsync(std::wstring path);
    ::winrt::Windows::Foundation::IAsyncOperation<::winrt::hstring>
        EncodeAvatarImageAsync(::winrt::Windows::Graphics::Imaging::SoftwareBitmap bitmap, AvatarCrop crop);
}
