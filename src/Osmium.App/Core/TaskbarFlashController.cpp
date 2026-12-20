module;
#include <windows.h>
#include <shobjidl_core.h>
module Osmium.Core.TaskbarFlashController;

import std;
import winrt_base;

namespace Osmium::Core
{
    struct TaskbarFlashController::Impl final
    {
        explicit Impl(std::uintptr_t hwnd) : m_activeWindow(reinterpret_cast<HWND>(hwnd)) { }
        ~Impl() { Clear(m_activeWindow); }

        void EnsureTaskbar() noexcept
        {
            if (m_taskbar || m_taskbarTried) return;
            m_taskbarTried = true;
            ::winrt::com_ptr<ITaskbarList3> value;
            if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER,
                __uuidof(ITaskbarList3), value.put_void())) && SUCCEEDED(value->HrInit()))
                m_taskbar = std::move(value);
        }

        void SetRed(HWND hwnd) noexcept
        {
            if (!hwnd) return;
            m_activeWindow = hwnd;
            m_redActive = true;
            m_ignoreCodeUntil = GetTickCount64() + 600;
            EnsureTaskbar();
            if (m_taskbar)
            {
                m_taskbar->SetProgressState(hwnd, TBPF_ERROR);
                m_taskbar->SetProgressValue(hwnd, 100, 100);
            }
        }

        void Clear(HWND hwnd) noexcept
        {
            HWND target = hwnd ? hwnd : m_activeWindow;
            if (!m_redActive && !target) return;
            m_redActive = false;
            m_ignoreCodeUntil = 0;
            if (target && m_taskbar) m_taskbar->SetProgressState(target, TBPF_NOPROGRESS);
            m_activeWindow = nullptr;
        }

        ::winrt::com_ptr<ITaskbarList3> m_taskbar;
        HWND m_activeWindow{};
        ULONGLONG m_ignoreCodeUntil{};
        bool m_taskbarTried{};
        bool m_redActive{};
    };

    TaskbarFlashController::TaskbarFlashController(std::uintptr_t windowHandle)
        : m_impl(std::make_unique<Impl>(windowHandle)) { }
    TaskbarFlashController::~TaskbarFlashController() = default;
    bool TaskbarFlashController::IsRedActive() const noexcept { return m_impl && m_impl->m_redActive; }
    void TaskbarFlashController::SetSolidRed(std::uintptr_t windowHandle) noexcept
    {
        if (m_impl) m_impl->SetRed(reinterpret_cast<HWND>(windowHandle));
    }
    void TaskbarFlashController::NotifyWindowActivated(std::uintptr_t windowHandle, bool pointerActivated) noexcept
    {
        if (!m_impl || !m_impl->m_redActive) return;
        if (!pointerActivated && GetTickCount64() < m_impl->m_ignoreCodeUntil) return;
        m_impl->Clear(reinterpret_cast<HWND>(windowHandle));
    }
    void TaskbarFlashController::Clear(std::uintptr_t windowHandle) noexcept
    {
        if (m_impl) m_impl->Clear(reinterpret_cast<HWND>(windowHandle));
    }
}
