#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <list>
#include <mutex>
#include <vector>

#include <Windows.h>
#include <wil/resource.h>

#include "Slipway.Core/Platform/Logger.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Shell/ForeignEntry.h"
#include "Shell/ShellMenu.h"

namespace skerry
{

// Reads and runs the menu entries of other programs. Their code runs in a process of its own, the menu host.
// If it crashes or hangs, only these entries are missing, and the next menu gets a new host.
class ForeignMenu
{
public:
    using FailureHandler = std::function<void(const slipway::FileError&)>;

    // thread waits for the host, so nothing else should depend on it.
    ForeignMenu(slipway::ShellThread& thread, std::filesystem::path host, slipway::Logger& logger) noexcept;
    ~ForeignMenu();
    ForeignMenu(const ForeignMenu&) = delete;
    ForeignMenu& operator=(const ForeignMenu&) = delete;

    // Either found or onFailure runs on the thread.
    void Read(ShellMenuRequest request, std::function<void(std::vector<ForeignEntry>)> found,
              FailureHandler onFailure);
    // For an entry of the menu that was read last. onFailure runs on any thread.
    void Run(uint32_t command, FailureHandler onFailure);

private:
    struct Host
    {
        wil::unique_process_handle process;
        DWORD processId{};
        wil::unique_handle requests;
        wil::unique_handle replies;
    };
    // A host that runs an entry. Ends by itself, but may stay as long as a window of the program is open.
    struct Running
    {
        wil::unique_process_handle process;
        std::wstring path;
        FailureHandler onFailure;
        std::atomic<bool> isFinished{};
        // Last member: waits for its callback before the others are gone.
        wil::unique_threadpool_wait wait;
    };

    [[nodiscard]] Host Start() const;
    void EndHangingHost();
    static void CALLBACK OnFinished(PTP_CALLBACK_INSTANCE, void* running, PTP_WAIT, TP_WAIT_RESULT) noexcept;

    slipway::ShellThread& m_thread;
    std::filesystem::path m_host;
    slipway::Logger& m_logger;
    // Only used on the thread.
    Host m_current;
    std::wstring m_path;
    std::list<Running> m_running;

    // While the thread waits for an answer. Guarded by the mutex.
    std::mutex m_mutex;
    HANDLE m_waitingFor{};
    std::chrono::steady_clock::time_point m_waitingSince;
};

} // namespace skerry
