#include <windows.h>

#include <filesystem>
#include <exception>
#include <memory>
#include <string>
#include <string_view>

namespace
{
    struct HandleCloser final
    {
        void operator()(void* handle) const noexcept { if (handle) CloseHandle(handle); }
    };
    using UniqueHandle = std::unique_ptr<void, HandleCloser>;

    UniqueHandle InheritableStandardHandle(DWORD kind)
    {
        const HANDLE source = GetStdHandle(kind);
        if (!source || source == INVALID_HANDLE_VALUE) return {};
        HANDLE copy{};
        if (!DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &copy, 0, TRUE, DUPLICATE_SAME_ACCESS))
            return {};
        return UniqueHandle(copy);
    }

    std::wstring_view ArgumentsAfterExecutable()
    {
        std::wstring_view command(GetCommandLineW());
        if (command.empty()) return {};
        if (command.front() == L'"')
        {
            const std::size_t end = command.find(L'"', 1);
            if (end == std::wstring_view::npos) return {};
            command.remove_prefix(end + 1);
        }
        else
        {
            const std::size_t end = command.find_first_of(L" \t");
            if (end == std::wstring_view::npos) return {};
            command.remove_prefix(end);
        }
        return command;
    }
}

int wmain()
{
    try
    {
        std::wstring module(32768, L'\0');
        const DWORD length = GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
        if (!length || length == module.size()) return 1;
        module.resize(length);
        const std::filesystem::path app = std::filesystem::path(module).parent_path() / L"Osmium.exe";
        std::wstring command = L"\"" + app.native() + L"\" --deployment-cli";
        command.append(ArgumentsAfterExecutable());
        if (command.size() >= 32767) return 2;

        const UniqueHandle input = InheritableStandardHandle(STD_INPUT_HANDLE);
        const UniqueHandle output = InheritableStandardHandle(STD_OUTPUT_HANDLE);
        const UniqueHandle error = InheritableStandardHandle(STD_ERROR_HANDLE);
        STARTUPINFOW startup{sizeof(startup)};
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = input.get();
        startup.hStdOutput = output.get();
        startup.hStdError = error.get();
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(app.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
            nullptr, app.parent_path().c_str(), &startup, &process)) return 1;
        const UniqueHandle processHandle(process.hProcess);
        const UniqueHandle threadHandle(process.hThread);
        if (WaitForSingleObject(processHandle.get(), INFINITE) != WAIT_OBJECT_0) return 1;
        DWORD exitCode = 1;
        if (!GetExitCodeProcess(processHandle.get(), &exitCode)) return 1;
        return static_cast<int>(exitCode);
    }
    catch (std::exception const&)
    {
        return 1;
    }
}
