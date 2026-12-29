#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Slipway.Core/Domain/FileError.h"
#include "Slipway.Core/Platform/ShellThread.h"

namespace skerry
{

// root has the form of Drive::root. Both are fast, because they access neither the files on the drive nor the
// network.
// Whether the user can take the drive or its disk out while the computer is running.
[[nodiscard]] bool CanEject(const std::wstring& root);
// Only network drives with a letter are connected at all.
[[nodiscard]] bool CanDisconnect(const std::wstring& root);

// The last ones first, as in Windows, because the first ones may be needed for new disks.
[[nodiscard]] std::vector<wchar_t> FreeDriveLetters();

struct NetworkDrive
{
    wchar_t letter{};
    // Such as \\server\share.
    std::wstring address;
    // Whether Windows connects it again after the next sign-in.
    bool isKept{true};
};

// Connects network drives, and separates drives from the computer. Windows itself asks for passwords, so
// Skerry never gets to see one. All handlers run on another thread. A question that the user has cancelled is
// not a failure.
class DriveConnections
{
public:
    using FailureHandler = std::function<void(const slipway::FileError&)>;

    // The thread is blocked while a server does not answer.
    explicit DriveConnections(slipway::ShellThread& thread) noexcept;

    // Windows shows it itself if another program still uses the drive.
    void Eject(std::wstring root, FailureHandler onFailure);
    void Connect(NetworkDrive drive, std::function<void()> connected, FailureHandler onFailure);
    // Fails while files on the drive are open.
    void Disconnect(std::wstring root, std::function<void()> disconnected, FailureHandler onFailure);

private:
    slipway::ShellThread& m_thread;
};

} // namespace skerry
