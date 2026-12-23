#include "FileError.h"

#include <format>
#include <utility>

#include <Windows.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

FileErrorKind KindOf(unsigned long code)
{
    switch (code)
    {
    case ERROR_ACCESS_DENIED:
    case ERROR_LOGON_FAILURE:
    case ERROR_PRIVILEGE_NOT_HELD:
        return FileErrorKind::AccessDenied;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
        return FileErrorKind::NotFound;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
        return FileErrorKind::InUse;
    case ERROR_NOT_READY:
    case ERROR_INVALID_DRIVE:
    case ERROR_BAD_NETPATH:
    case ERROR_BAD_NET_NAME:
    case ERROR_NETNAME_DELETED:
    case ERROR_NETWORK_UNREACHABLE:
    case ERROR_HOST_UNREACHABLE:
    case ERROR_SEM_TIMEOUT:
    case ERROR_DEVICE_NOT_CONNECTED:
        return FileErrorKind::Unavailable;
    case ERROR_DIRECTORY:
        return FileErrorKind::NotAFolder;
    case ERROR_INVALID_NAME:
    case ERROR_BAD_PATHNAME:
        return FileErrorKind::InvalidPath;
    default:
        return FileErrorKind::Other;
    }
}

} // namespace

FileError FileError::FromWin32(unsigned long code, std::wstring path)
{
    return {KindOf(code), code, std::move(path)};
}

FileError FileError::FromHresult(long result, std::wstring path)
{
    if (HRESULT_FACILITY(result) == FACILITY_WIN32)
    {
        return FromWin32(HRESULT_CODE(result), std::move(path));
    }
    return {FileErrorKind::Other, static_cast<unsigned long>(result), std::move(path)};
}

std::wstring FileError::Message() const
{
    switch (kind)
    {
    case FileErrorKind::AccessDenied:
        return L"Du hast keine Berechtigung für diesen Ort.";
    case FileErrorKind::NotFound:
        return L"Dieser Ort existiert nicht oder nicht mehr.";
    case FileErrorKind::InUse:
        return L"Ein anderes Programm verwendet die Datei gerade.";
    case FileErrorKind::Unavailable:
        return L"Das Laufwerk oder die Netzwerkfreigabe ist nicht erreichbar.";
    case FileErrorKind::NotAFolder:
        return L"Das ist kein Ordner.";
    case FileErrorKind::InvalidPath:
        return L"Das ist kein gültiger Pfad. Erwartet wird zum Beispiel C:\\Ordner.";
    case FileErrorKind::Other:
        return std::format(L"Windows meldet den Fehler 0x{:X}.", code);
    }
    FAIL_FAST();
}

} // namespace skerry
