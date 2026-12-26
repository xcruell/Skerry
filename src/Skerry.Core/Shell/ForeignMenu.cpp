#include "ForeignMenu.h"

#include <format>
#include <utility>

#include <wil/result.h>

#include "Shell/MenuMessages.h"

namespace skerry
{

namespace
{

// Loading the extensions of many programs for the first time may take seconds.
constexpr std::chrono::seconds LongestWait{15};

} // namespace

ForeignMenu::ForeignMenu(slipway::ShellThread& thread, std::filesystem::path host,
                         slipway::Logger& logger) noexcept
    : m_thread{thread}, m_host{std::move(host)}, m_logger{logger}
{
}

ForeignMenu::~ForeignMenu()
{
    // The thread lives longer, and may still wait for an answer that nobody needs any more.
    const std::scoped_lock lock{m_mutex};
    if (m_waitingFor)
    {
        LOG_IF_WIN32_BOOL_FALSE(TerminateProcess(m_waitingFor, ERROR_CANCELLED));
    }
}

ForeignMenu::Host ForeignMenu::Start() const
{
    // The host inherits only its own two ends.
    SECURITY_ATTRIBUTES inheritable{.nLength = sizeof(inheritable), .bInheritHandle = TRUE};
    Host host;
    wil::unique_handle requests;
    wil::unique_handle replies;
    THROW_IF_WIN32_BOOL_FALSE(CreatePipe(&requests, &host.requests, &inheritable, 0));
    THROW_IF_WIN32_BOOL_FALSE(CreatePipe(&host.replies, &replies, &inheritable, 0));
    THROW_IF_WIN32_BOOL_FALSE(SetHandleInformation(host.requests.get(), HANDLE_FLAG_INHERIT, 0));
    THROW_IF_WIN32_BOOL_FALSE(SetHandleInformation(host.replies.get(), HANDLE_FLAG_INHERIT, 0));

    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<uint8_t> memory(size);
    const auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(memory.data());
    THROW_IF_WIN32_BOOL_FALSE(InitializeProcThreadAttributeList(attributes, 1, 0, &size));
    const auto release = wil::scope_exit([&] { DeleteProcThreadAttributeList(attributes); });
    HANDLE inherited[]{requests.get(), replies.get()};
    THROW_IF_WIN32_BOOL_FALSE(UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                                        inherited, sizeof(inherited), nullptr, nullptr));

    // CreateProcess may write into this text.
    std::wstring commandLine = std::format(L"\"{}\" {} {}", m_host.wstring(), HandleToULong(requests.get()),
                                           HandleToULong(replies.get()));
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.lpAttributeList = attributes;
    wil::unique_process_information process;
    THROW_IF_WIN32_BOOL_FALSE(CreateProcessW(m_host.c_str(), commandLine.data(), nullptr, nullptr, TRUE,
                                             EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                             m_host.parent_path().c_str(), &startup.StartupInfo, &process));
    host.processId = process.dwProcessId;
    host.process.reset(std::exchange(process.hProcess, nullptr));
    return host;
}

void ForeignMenu::EndHangingHost()
{
    const std::scoped_lock lock{m_mutex};
    if (m_waitingFor && std::chrono::steady_clock::now() - m_waitingSince > LongestWait)
    {
        LOG_IF_WIN32_BOOL_FALSE(TerminateProcess(m_waitingFor, ERROR_TIMEOUT));
    }
}

void ForeignMenu::Read(ShellMenuRequest request, std::function<void(std::vector<ForeignEntry>)> found,
                       FailureHandler onFailure)
{
    EndHangingHost();
    m_thread.Post(
        [this, request = std::move(request), found = std::move(found), onFailure = std::move(onFailure)] {
            std::erase_if(m_running, [](const Running& running) { return running.isFinished.load(); });
            if (!m_current.process || WaitForSingleObject(m_current.process.get(), 0) == WAIT_OBJECT_0)
            {
                // An extension may also crash the host after it has answered.
                m_current = Start();
            }
            {
                const std::scoped_lock lock{m_mutex};
                m_waitingFor = m_current.process.get();
                m_waitingSince = std::chrono::steady_clock::now();
            }
            m_path = request.paths.front();
            std::optional<MenuHostReply> reply;
            if (Send(m_current.requests.get(), MenuHostRequest{.menu = request}))
            {
                reply = ReceiveReply(m_current.replies.get());
            }
            {
                const std::scoped_lock lock{m_mutex};
                m_waitingFor = nullptr;
            }
            if (!reply)
            {
                // It has crashed, or was ended because it did not answer.
                m_logger.Write(slipway::LogLevel::Warning, L"Menu host", L"Ended without an answer");
                m_current = {};
                onFailure(slipway::FileError::FromWin32(ERROR_BROKEN_PIPE, m_path));
            }
            else if (reply->error)
            {
                onFailure(*reply->error);
            }
            else
            {
                found(std::move(reply->entries));
            }
        });
}

void ForeignMenu::Run(uint32_t command, FailureHandler onFailure)
{
    m_thread.Post([this, command, onFailure = std::move(onFailure)] {
        Host host = std::exchange(m_current, {});
        if (!host.process)
        {
            onFailure(slipway::FileError::FromWin32(ERROR_BROKEN_PIPE, m_path));
            return;
        }
        // Lets the windows of the program appear in front. Windows refuses it if Skerry itself is not in
        // front any more, and then they should not be either.
        static_cast<void>(AllowSetForegroundWindow(host.processId));
        const bool isSent = Send(host.requests.get(), MenuHostRequest{.command = command});
        if (!isSent)
        {
            onFailure(slipway::FileError::FromWin32(ERROR_BROKEN_PIPE, m_path));
            return;
        }
        Running& running = m_running.emplace_back();
        running.process = std::move(host.process);
        running.path = m_path;
        running.onFailure = onFailure;
        running.wait.reset(CreateThreadpoolWait(OnFinished, &running, nullptr));
        THROW_LAST_ERROR_IF_NULL(running.wait);
        SetThreadpoolWait(running.wait.get(), running.process.get(), nullptr);
    });
}

void CALLBACK ForeignMenu::OnFinished(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT) noexcept
{
    auto& running = *static_cast<Running*>(context);
    try
    {
        DWORD result = 0;
        THROW_IF_WIN32_BOOL_FALSE(GetExitCodeProcess(running.process.get(), &result));
        if (result != ERROR_SUCCESS)
        {
            running.onFailure(slipway::FileError::FromHresult(static_cast<HRESULT>(result), running.path));
        }
    }
    CATCH_LOG();
    running.isFinished = true;
}

} // namespace skerry
