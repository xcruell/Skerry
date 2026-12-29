#include "MenuHost.h"

#include <chrono>
#include <future>
#include <optional>

#include <ShlObj.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wrl/implements.h>

#include "Shell/MenuMessages.h"

namespace skerry
{

namespace
{

// Programs hold on to this while they work on threads of their own, so that the process does not end below
// them.
class ProcessReference
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                          IUnknown>
{
public:
    [[nodiscard]] bool IsInUse()
    {
        AddRef();
        // One is held here, and one by Windows.
        return Release() > 2;
    }
};

bool HasVisibleWindow()
{
    bool isVisible = false;
    // Returns false as soon as one was found, which is not an error.
    EnumWindows(
        [](HWND window, LPARAM found) -> BOOL {
            DWORD process = 0;
            GetWindowThreadProcessId(window, &process);
            if (process == GetCurrentProcessId() && IsWindowVisible(window))
            {
                *reinterpret_cast<bool*>(found) = true;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&isVisible));
    return isVisible;
}

void AnswerMessages()
{
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

// Windows tells every window some news, such as another standard program for a type of files, and waits for
// each answer. The menu has windows on this thread, so reading the pipe here would make other programs hang
// until the next request.
std::optional<MenuHostRequest> WaitForRequest(HANDLE requests)
{
    const wil::unique_event hasEnded{wil::EventOptions::ManualReset};
    auto request = std::async(std::launch::async, [&] {
        const auto end = hasEnded.SetEvent_scope_exit();
        return ReceiveRequest(requests);
    });
    const HANDLE end = hasEnded.get();
    for (;;)
    {
        const DWORD result = MsgWaitForMultipleObjectsEx(1, &end, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        THROW_LAST_ERROR_IF(result == WAIT_FAILED);
        if (result == WAIT_OBJECT_0)
        {
            return request.get();
        }
        AnswerMessages();
    }
}

// Some programs start their work on a thread and do not tell anybody. They get this time to begin.
void WaitForProgram(ProcessReference& reference)
{
    using Clock = std::chrono::steady_clock;
    constexpr std::chrono::seconds TimeToBegin{10};
    constexpr DWORD Interval = 250;
    const auto end = Clock::now() + TimeToBegin;
    while (Clock::now() < end || reference.IsInUse() || HasVisibleWindow())
    {
        THROW_LAST_ERROR_IF(MsgWaitForMultipleObjectsEx(0, nullptr, Interval, QS_ALLINPUT,
                                                        MWMO_INPUTAVAILABLE) == WAIT_FAILED);
        AnswerMessages();
    }
}

} // namespace

HRESULT RunMenuHost(HANDLE requests, HANDLE replies)
{
    THROW_IF_FAILED(OleInitialize(nullptr));
    const auto uninitialize = wil::scope_exit([] { OleUninitialize(); });
    const auto reference = Microsoft::WRL::Make<ProcessReference>();
    THROW_IF_NULL_ALLOC(reference);
    SHSetInstanceExplorer(reference.Get());

    std::optional<ShellMenu> menu;
    while (const auto request = WaitForRequest(requests))
    {
        if (!request->menu)
        {
            RETURN_HR_IF(E_UNEXPECTED, !menu);
            const auto result = menu->Run(request->command);
            if (!result.HasValue())
            {
                return HRESULT_FROM_WIN32(result.Error().code);
            }
            WaitForProgram(*reference.Get());
            return S_OK;
        }
        menu.reset();
        auto created = ShellMenu::Create(*request->menu);
        MenuHostReply reply;
        if (created.HasValue())
        {
            menu.emplace(std::move(created).Value());
            reply.entries = menu->Entries();
        }
        else
        {
            reply.error = created.Error();
        }
        if (!Send(replies, reply))
        {
            break;
        }
    }
    return S_OK;
}

} // namespace skerry
