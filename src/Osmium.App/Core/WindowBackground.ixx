export module Osmium.Core.WindowBackground;

import std;

export namespace Osmium::Core
{
    struct WindowBackground final
    {
        std::vector<std::uint8_t> png;
        double brightness{0.5};
        std::optional<std::uint32_t> accent;
    };

    class WindowBackgroundStore final
    {
    public:
        explicit WindowBackgroundStore(std::filesystem::path dataDirectory);
        bool Exists() const noexcept;
        WindowBackground Load() const;
        WindowBackground ImportFile(std::filesystem::path const& source, std::stop_token cancellation) const;
        WindowBackground ImportUrl(std::wstring_view url, std::stop_token cancellation) const;
        void Remove() const;

    private:
        WindowBackground Save(std::span<std::uint8_t const> bytes, std::stop_token cancellation) const;
        std::filesystem::path m_path;
        std::filesystem::path m_legacyPath;
    };
}
