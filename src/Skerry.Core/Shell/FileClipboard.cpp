#include "FileClipboard.h"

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

ClipboardFiles ReadFileData(IDataObject& data)
{
    ClipboardFiles files;
    FORMATETC pathFormat{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    if (data.QueryGetData(&pathFormat) != S_OK)
    {
        return files;
    }
    wil::unique_stg_medium paths;
    THROW_IF_FAILED(data.GetData(&pathFormat, &paths));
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
        THROW_IF_FAILED(data.GetData(&effectFormat, &effect));
        THROW_HR_IF(E_UNEXPECTED, GlobalSize(effect.hGlobal) < sizeof(DWORD));
        const wil::unique_hglobal_locked content{effect.hGlobal};
        THROW_LAST_ERROR_IF_NULL(content);
        const DWORD allowed = *static_cast<const DWORD*>(content.get());
        files.isCut = WI_IsFlagSet(allowed, DROPEFFECT_MOVE) && WI_IsFlagClear(allowed, DROPEFFECT_COPY);
    }
    return files;
}

FileClipboard::FileClipboard(slipway::ShellThread& thread) noexcept : m_thread{thread} {}

void FileClipboard::Write(std::vector<std::wstring> paths, bool isCut,
                          std::function<void(const slipway::FileError&)> onFailure)
{
    m_thread.Post([paths = std::move(paths), isCut, onFailure = std::move(onFailure)] {
        const auto data = CreateFileData(paths, isCut);
        if (!data.HasValue())
        {
            onFailure(data.Error());
            return;
        }
        HRESULT result = OleSetClipboard(data.Value().get());
        if (SUCCEEDED(result))
        {
            // Hands over a complete copy, which stays available after Skerry was closed.
            result = OleFlushClipboard();
        }
        if (FAILED(result))
        {
            onFailure(slipway::FileError::FromHresult(result, paths.front()));
        }
    });
}

void FileClipboard::Read(std::function<void(slipway::Result<ClipboardFiles>)> completed)
{
    m_thread.Post([completed = std::move(completed)] {
        const DWORD version = GetClipboardSequenceNumber();
        wil::com_ptr<IDataObject> data;
        if (const HRESULT result = OleGetClipboard(&data); FAILED(result))
        {
            completed(slipway::FileError::FromHresult(result, {}));
            return;
        }
        ClipboardFiles files = ReadFileData(*data);
        files.version = version;
        completed(std::move(files));
    });
}

void FileClipboard::FinishMove(unsigned long version,
                               std::function<void(const slipway::FileError&)> onFailure)
{
    m_thread.Post([version, onFailure = std::move(onFailure)] {
        if (GetClipboardSequenceNumber() != version)
        {
            return;
        }
        if (const HRESULT result = OleSetClipboard(nullptr); FAILED(result))
        {
            onFailure(slipway::FileError::FromHresult(result, {}));
        }
    });
}

} // namespace skerry
