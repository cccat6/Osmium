module;
#include <windows.h>

module Osmium.Core.StartupDiagnostics;

import std;
import winrt_base;
import Osmium.Core.SettingsService;
import Osmium.Core.LocalizationService;

namespace Osmium::Core
{
    namespace
    {
        std::optional<std::filesystem::path> WriteStartupLog(std::filesystem::path const& directory, std::wstring_view detail) noexcept
        {
            try
            {
                std::filesystem::create_directories(directory);
                const std::filesystem::path path = directory / L"startup_crash.log";
                std::ofstream stream(path, std::ios::binary | std::ios::app);
                if (!stream) return std::nullopt;
                SYSTEMTIME time{};
                GetLocalTime(&time);
                stream << std::format("[{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03}] Stage=Program.Main\n",
                    time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
                stream << winrt::to_string(detail) << "\n\n";
                stream.close();
                return stream ? std::optional{path} : std::nullopt;
            }
            catch (...) { return std::nullopt; }
        }

        std::optional<std::filesystem::path> WriteStartupLog(std::wstring_view detail) noexcept
        {
            try
            {
                std::array<wchar_t, 32768> executable{};
                const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
                if (length && length < executable.size())
                {
                    const std::filesystem::path root = std::filesystem::path(std::wstring_view(executable.data(), length)).parent_path();
                    const SettingsService settings(root);
                    if (const std::optional<std::filesystem::path> path = WriteStartupLog(settings.DataDirectory() / L"logs", detail))
                        return path;
                }
            }
            catch (...) {}
            try
            {
                return WriteStartupLog(std::filesystem::temp_directory_path() / L"Osmium", detail);
            }
            catch (...) { return std::nullopt; }
        }
    }

    void ReportStartupFailure(std::wstring_view detail, bool showDialog) noexcept
    {
        const std::optional<std::filesystem::path> log = WriteStartupLog(detail);
        if (!showDialog) return;
        try
        {
            std::wstring caption = LocalizationService::GetString(L"Startup_ErrorCaption");
            if (caption == L"Startup_ErrorCaption") caption = L"Osmium Startup Error";
            const std::array<std::wstring, 1> stage{L"Program.Main"};
            std::wstring title = LocalizationService::Format(L"Startup_ErrorTitleFmt", stage);
            if (title == L"Startup_ErrorTitleFmt") title = L"Osmium failed to start.";
            std::wstring message = title + L"\n\n" + std::wstring(detail);
            if (log)
                message += L"\n\n" + LocalizationService::GetString(L"Startup_CrashLogSavedFmt") + L"\n" + log->native();
            MessageBoxW(nullptr, message.c_str(), caption.c_str(), MB_OK | MB_ICONERROR);
        }
        catch (...)
        {
            MessageBoxW(nullptr, L"Osmium could not start.", L"Osmium Startup Error", MB_OK | MB_ICONERROR);
        }
    }
}
