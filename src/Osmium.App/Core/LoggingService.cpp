module;
#include <windows.h>

module Osmium.Core.LoggingService;

import std;

namespace Osmium::Core
{
    LoggingService::LoggingService(std::filesystem::path const& dataDirectory)
        : directory_(dataDirectory / L"logs")
    {
        std::error_code error;
        std::filesystem::create_directories(directory_, error);
        PruneOldLogs();
        const auto unixSeconds = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        filePath_ = directory_ / (L"Osmium-" + std::to_wstring(unixSeconds) + L".log");
        std::lock_guard lock(mutex_);
        OpenWriterLocked();
    }

    LoggingService::~LoggingService()
    {
        std::lock_guard lock(mutex_);
        disposed_ = true;
        if (writer_.is_open()) writer_.close();
    }

    void LoggingService::OpenWriterLocked(bool append)
    {
        std::error_code error;
        std::filesystem::create_directories(directory_, error);
        writer_.clear();
        writer_.open(filePath_, std::ios::out | (append ? std::ios::app : std::ios::trunc));
    }

    void LoggingService::Info(std::string const& message) { Write("INFO", message); }
    void LoggingService::Warn(std::string const& message) { Write("WARN", message); }
    void LoggingService::Error(std::string const& message) { Write("ERROR", message); }
    void LoggingService::RawNative(std::string const& message) { Write("NATIVE", message); }

    std::vector<std::string> LoggingService::RecentLines() const
    {
        std::lock_guard lock(mutex_);
        return recentLines_;
    }

    std::pair<int, std::uintmax_t> LoggingService::StorageStats()
    {
        {
            std::lock_guard lock(mutex_);
            if (writer_.is_open()) writer_.flush();
        }

        std::error_code error;
        const bool exists = std::filesystem::exists(directory_, error);
        if (error) throw std::filesystem::filesystem_error("Could not inspect the log directory", directory_, error);
        if (!exists) return {0, 0};

        int count = 0;
        std::uintmax_t size = 0;
        for (std::filesystem::recursive_directory_iterator item(directory_, error), end;
            !error && item != end; item.increment(error))
        {
            std::error_code fileError;
            const bool regular = item->is_regular_file(fileError);
            if (fileError) throw std::filesystem::filesystem_error("Could not inspect a log entry", item->path(), fileError);
            if (!regular) continue;
            const std::uintmax_t bytes = item->file_size(fileError);
            if (fileError) throw std::filesystem::filesystem_error("Could not read a log entry size", item->path(), fileError);
            size += bytes;
            ++count;
        }
        if (error) throw std::filesystem::filesystem_error("Could not enumerate the log directory", directory_, error);
        return {count, size};
    }

    std::pair<int, std::uintmax_t> LoggingService::ClearLogs()
    {
        std::lock_guard lock(mutex_);
        if (disposed_) return {0, 0};
        if (writer_.is_open()) writer_.close();
        int deleted = 0;
        std::uintmax_t freed = 0;
        std::error_code failure;
        const auto rememberFailure = [&failure](std::error_code const& error)
        {
            if (error && !failure) failure = error;
        };
        try
        {
            std::error_code error;
            const bool exists = std::filesystem::exists(directory_, error);
            rememberFailure(error);
            if (exists)
            {
                for (std::filesystem::recursive_directory_iterator item(directory_, error), end;
                    !error && item != end; item.increment(error))
                {
                    std::error_code fileError;
                    const bool regular = item->is_regular_file(fileError);
                    if (fileError) { rememberFailure(fileError); continue; }
                    if (!regular) continue;
                    const std::uintmax_t bytes = item->file_size(fileError);
                    if (fileError) { rememberFailure(fileError); continue; }
                    if (std::filesystem::remove(item->path(), fileError)) { ++deleted; freed += bytes; }
                    rememberFailure(fileError);
                }
                rememberFailure(error);
                error.clear();
                std::vector<std::filesystem::path> directories;
                for (std::filesystem::recursive_directory_iterator item(directory_, error), end;
                    !error && item != end; item.increment(error))
                {
                    std::error_code entryError;
                    if (item->is_directory(entryError)) directories.push_back(item->path());
                    rememberFailure(entryError);
                }
                rememberFailure(error);
                std::sort(directories.begin(), directories.end(), [](auto const& left, auto const& right)
                    { return left.native().size() > right.native().size(); });
                for (const std::filesystem::path& path : directories)
                {
                    std::error_code directoryError;
                    std::filesystem::remove(path, directoryError);
                    rememberFailure(directoryError);
                }
            }
        }
        catch (...)
        {
            OpenWriterLocked(true);
            throw;
        }
        recentLines_.clear();
        // A failed deletion must not truncate the current log when it is reopened.
        OpenWriterLocked(true);
        if (failure) throw std::filesystem::filesystem_error("Could not clear all local logs", directory_, failure);
        if (!writer_.is_open())
            throw std::filesystem::filesystem_error("Could not reopen the current log", filePath_,
                std::make_error_code(std::errc::io_error));
        return {deleted, freed};
    }

    void LoggingService::Write(char const* level, std::string const& message)
    {
        SYSTEMTIME local{};
        GetLocalTime(&local);
        const auto value = std::format("{:02}:{:02}:{:02}.{:03} [{}] {}", local.wHour, local.wMinute, local.wSecond,
            local.wMilliseconds, level, message);
        std::lock_guard lock(mutex_);
        recentLines_.push_back(value);
        if (recentLines_.size() > 300) recentLines_.erase(recentLines_.begin(), recentLines_.begin() +
            static_cast<std::ptrdiff_t>(recentLines_.size() - 300));
        if (!disposed_ && writer_.is_open()) writer_ << value << '\n' << std::flush;
    }

    void LoggingService::PruneOldLogs()
    {
        std::error_code error;
        struct LogFile final
        {
            FILETIME created;
            std::filesystem::path path;
        };
        std::vector<LogFile> files;
        for (std::filesystem::directory_iterator item(directory_, error), end;
            !error && item != end; item.increment(error))
        {
            std::error_code fileError;
            if (!item->is_regular_file(fileError) || fileError ||
                !item->path().filename().native().starts_with(L"Osmium-") || item->path().extension() != L".log") continue;
            WIN32_FILE_ATTRIBUTE_DATA attributes{};
            if (GetFileAttributesExW(item->path().c_str(), GetFileExInfoStandard, &attributes))
                files.push_back({attributes.ftCreationTime, item->path()});
        }
        std::sort(files.begin(), files.end(), [](LogFile const& left, LogFile const& right)
            { return CompareFileTime(&left.created, &right.created) > 0; });
        for (std::size_t i = 9; i < files.size(); ++i) std::filesystem::remove(files[i].path, error);
    }
}
