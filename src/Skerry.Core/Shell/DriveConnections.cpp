#include "Shell/DriveConnections.h"

#include <Windows.h>
#include <shellapi.h>
#include <winioctl.h>
#include <winnetwk.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

bool HasLetter(const std::wstring& root)
{
    return root.size() == 3 && root[1] == L':';
}

std::wstring DeviceOf(const std::wstring& root)
{
    return root.substr(0, 2);
}

// USB hard disks look like built-in ones otherwise.
bool IsPluggable(const std::wstring& root)
{
    // Asking for no rights does not touch the disk.
    const wil::unique_hfile volume{CreateFileW((LR"(\\.\)" + DeviceOf(root)).c_str(), 0,
                                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                                               nullptr)};
    STORAGE_HOTPLUG_INFO info{.Size = sizeof(info)};
    DWORD read = 0;
    return volume &&
           DeviceIoControl(volume.get(), IOCTL_STORAGE_GET_HOTPLUG_INFO, nullptr, 0, &info, sizeof(info),
                           &read, nullptr) &&
           (info.DeviceHotplug || info.MediaRemovable);
}

} // namespace

bool CanEject(const std::wstring& root)
{
    if (!HasLetter(root))
    {
        return false;
    }
    switch (GetDriveTypeW(root.c_str()))
    {
    case DRIVE_REMOVABLE:
    case DRIVE_CDROM:
        return true;
    case DRIVE_FIXED:
        return IsPluggable(root);
    default:
        return false;
    }
}

bool CanDisconnect(const std::wstring& root)
{
    return HasLetter(root) && GetDriveTypeW(root.c_str()) == DRIVE_REMOTE;
}

std::vector<wchar_t> FreeDriveLetters()
{
    const DWORD used = GetLogicalDrives();
    THROW_LAST_ERROR_IF(used == 0);
    std::vector<wchar_t> letters;
    // A and B belong to floppy disks.
    for (wchar_t letter = L'Z'; letter > L'B'; --letter)
    {
        if ((used & (1u << (letter - L'A'))) == 0)
        {
            letters.push_back(letter);
        }
    }
    return letters;
}

DriveConnections::DriveConnections(slipway::ShellThread& thread) noexcept : m_thread{thread} {}

void DriveConnections::Eject(std::wstring root, FailureHandler onFailure)
{
    m_thread.Post([root = std::move(root), onFailure = std::move(onFailure)] {
        SHELLEXECUTEINFOW info{};
        info.cbSize = sizeof(info);
        // The verb belongs to the shell, not to a program, which the mask tells Windows.
        info.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI;
        info.lpVerb = L"eject";
        info.lpFile = root.c_str();
        info.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&info))
        {
            if (const DWORD error = GetLastError(); error != ERROR_CANCELLED)
            {
                onFailure(slipway::FileError::FromWin32(error, root));
            }
        }
    });
}

void DriveConnections::Connect(NetworkDrive drive, std::function<void()> connected, FailureHandler onFailure)
{
    m_thread.Post(
        [drive = std::move(drive), connected = std::move(connected), onFailure = std::move(onFailure)] {
            std::wstring device{drive.letter, L':'};
            std::wstring address = drive.address;
            NETRESOURCEW resource{};
            resource.dwType = RESOURCETYPE_DISK;
            resource.lpLocalName = device.data();
            resource.lpRemoteName = address.data();
            const DWORD error =
                WNetAddConnection3W(nullptr, &resource, nullptr, nullptr,
                                    CONNECT_INTERACTIVE | (drive.isKept ? CONNECT_UPDATE_PROFILE : 0));
            if (error == NO_ERROR)
            {
                connected();
            }
            else if (error != ERROR_CANCELLED)
            {
                onFailure(slipway::FileError::FromWin32(error, drive.address));
            }
        });
}

void DriveConnections::Disconnect(std::wstring root, std::function<void()> disconnected,
                                  FailureHandler onFailure)
{
    m_thread.Post(
        [root = std::move(root), disconnected = std::move(disconnected), onFailure = std::move(onFailure)] {
            const DWORD error = WNetCancelConnection2W(DeviceOf(root).c_str(), CONNECT_UPDATE_PROFILE, FALSE);
            if (error == NO_ERROR)
            {
                disconnected();
            }
            else
            {
                onFailure(slipway::FileError::FromWin32(error, root));
            }
        });
}

} // namespace skerry
