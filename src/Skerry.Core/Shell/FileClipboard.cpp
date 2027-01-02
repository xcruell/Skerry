#include "FileClipboard.h"

#include <chrono>
#include <utility>

#include <ShlObj.h>
#include <shellapi.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Slipway.Core/Shell/ShellItems.h"

namespace skerry
{

namespace
{

FORMATETC MemoryFormat(const wchar_t* name)
{
    const UINT format = RegisterClipboardFormatW(name);
    THROW_LAST_ERROR_IF(format == 0);
    return {static_cast<CLIPFORMAT>(format), nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
}

void SetEffect(IDataObject& data, const wchar_t* formatName, DWORD effect)
{
    wil::unique_hglobal memory{GlobalAlloc(GMEM_MOVEABLE, sizeof(effect))};
    THROW_LAST_ERROR_IF_NULL(memory);
    {
        const wil::unique_hglobal_locked content{memory.get()};
        THROW_LAST_ERROR_IF_NULL(content);
        *static_cast<DWORD*>(content.get()) = effect;
    }
    FORMATETC format = MemoryFormat(formatName);
    STGMEDIUM medium{.tymed = TYMED_HGLOBAL, .hGlobal = memory.get()};
    // The data object owns the memory from now on.
    THROW_IF_FAILED(data.SetData(&format, &medium, TRUE));
    memory.release();
}

// Other programs usually need the clipboard for a few milliseconds.
constexpr std::chrono::milliseconds BusyPause{50};
constexpr int MostAttempts = 20;

struct ClipboardUse
{
    std::function<HRESULT()> action;
    std::function<void(HRESULT)> completed;
};

void Attempt(slipway::ShellThread& thread, ClipboardUse use, int attemptsLeft)
{
    auto attempt = [&thread, use = std::move(use), attemptsLeft] {
        const HRESULT result = use.action();
        if (result == CLIPBRD_E_CANT_OPEN && attemptsLeft > 1)
        {
            Attempt(thread, use, attemptsLeft - 1);
        }
        else
        {
            use.completed(result);
        }
    };
    if (attemptsLeft == MostAttempts)
    {
        thread.Post(std::move(attempt));
    }
    else
    {
        thread.PostLater(BusyPause, std::move(attempt));
    }
}

} // namespace

slipway::Result<wil::com_ptr<IDataObject>> CreateFileData(const std::vector<std::wstring>& paths, bool isCut)
{
    auto data = slipway::CreateFileDataObject(paths);
    if (data.HasValue())
    {
        SetEffect(*data.Value(), CFSTR_PREFERREDDROPEFFECT,
                  isCut ? DROPEFFECT_MOVE : DROPEFFECT_COPY | DROPEFFECT_LINK);
    }
    return data;
}

slipway::Result<ClipboardFiles> ReadFileData(IDataObject& data)
{
    ClipboardFiles files;
    FORMATETC pathFormat{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    if (data.QueryGetData(&pathFormat) != S_OK)
    {
        return files;
    }
    wil::unique_stg_medium paths;
    if (const HRESULT result = data.GetData(&pathFormat, &paths); FAILED(result))
    {
        return slipway::FileError::FromHresult(result, {});
    }
    const auto drop = static_cast<HDROP>(paths.hGlobal);
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT index = 0; index < count; ++index)
    {
        std::wstring path(DragQueryFileW(drop, index, nullptr, 0), L'\0');
        THROW_HR_IF(E_UNEXPECTED,
                    DragQueryFileW(drop, index, path.data(), static_cast<UINT>(path.size()) + 1) == 0);
        files.paths.push_back(std::move(path));
    }

    // Programs that only copy do not always say so.
    FORMATETC effectFormat = MemoryFormat(CFSTR_PREFERREDDROPEFFECT);
    if (data.QueryGetData(&effectFormat) == S_OK)
    {
        wil::unique_stg_medium effect;
        // Without an answer, a move could become a copy or the other way round.
        if (const HRESULT result = data.GetData(&effectFormat, &effect); FAILED(result))
        {
            return slipway::FileError::FromHresult(result, {});
        }
        THROW_HR_IF(E_UNEXPECTED, GlobalSize(effect.hGlobal) < sizeof(DWORD));
        const wil::unique_hglobal_locked content{effect.hGlobal};
        THROW_LAST_ERROR_IF_NULL(content);
        const DWORD allowed = *static_cast<const DWORD*>(content.get());
        files.isCut = WI_IsFlagSet(allowed, DROPEFFECT_MOVE) && WI_IsFlagClear(allowed, DROPEFFECT_COPY);
    }
    return files;
}

void UseClipboard(slipway::ShellThread& thread, std::function<HRESULT()> action,
                  std::function<void(HRESULT)> completed)
{
    Attempt(thread, {std::move(action), std::move(completed)}, MostAttempts);
}

FileClipboard::FileClipboard(slipway::ShellThread& thread) noexcept : m_thread{thread} {}

void FileClipboard::Write(std::vector<std::wstring> paths, bool isCut,
                          std::function<void(const slipway::FileError&)> onFailure)
{
    m_thread.Post([&thread = m_thread, lastWrite = m_lastWrite, paths = std::move(paths), isCut,
                   onFailure = std::move(onFailure)] {
        const auto data = CreateFileData(paths, isCut);
        if (!data.HasValue())
        {
            onFailure(data.Error());
            return;
        }
        const auto fail = [onFailure, path = paths.front()](HRESULT result) {
            if (FAILED(result))
            {
                onFailure(slipway::FileError::FromHresult(result, path));
            }
        };
        const auto ifStillWanted = [lastWrite, number = ++*lastWrite](auto action) {
            return [lastWrite, number, action] { return *lastWrite == number ? action() : S_FALSE; };
        };
        const auto offer = [files = data.Value()] { return OleSetClipboard(files.get()); };
        // Hands over a complete copy, which stays available after Skerry was closed.
        const auto handOver = [files = data.Value()] {
            // Somebody else may have copied something meanwhile.
            return OleIsCurrentClipboard(files.get()) == S_OK ? OleFlushClipboard() : S_FALSE;
        };
        UseClipboard(thread, ifStillWanted(offer), [&thread, ifStillWanted, handOver, fail](HRESULT result) {
            if (result == S_OK)
            {
                UseClipboard(thread, ifStillWanted(handOver), fail);
            }
            else
            {
                fail(result);
            }
        });
    });
}

void FileClipboard::Read(std::function<void(slipway::Result<ClipboardFiles>)> completed)
{
    const auto read = std::make_shared<std::optional<slipway::Result<ClipboardFiles>>>();
    UseClipboard(
        m_thread,
        [read] {
            const DWORD version = GetClipboardSequenceNumber();
            wil::com_ptr<IDataObject> data;
            if (const HRESULT result = OleGetClipboard(&data); FAILED(result))
            {
                *read = slipway::FileError::FromHresult(result, {});
                return result;
            }
            slipway::Result<ClipboardFiles> files = ReadFileData(*data);
            const HRESULT result = files.HasValue() ? S_OK : static_cast<HRESULT>(files.Error().code);
            if (files.HasValue())
            {
                ClipboardFiles found = std::move(files).Value();
                found.version = version;
                *read = std::move(found);
            }
            else
            {
                *read = files.Error();
            }
            return result;
        },
        [read, completed = std::move(completed)](HRESULT) { completed(std::move(read->value())); });
}

void FileClipboard::FinishMove(unsigned long version,
                               std::function<void(const slipway::FileError&)> onFailure)
{
    UseClipboard(
        m_thread,
        [version] { return GetClipboardSequenceNumber() == version ? OleSetClipboard(nullptr) : S_FALSE; },
        [onFailure = std::move(onFailure)](HRESULT result) {
            if (FAILED(result))
            {
                onFailure(slipway::FileError::FromHresult(result, {}));
            }
        });
}

} // namespace skerry
