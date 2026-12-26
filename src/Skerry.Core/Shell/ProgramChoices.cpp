#include "ProgramChoices.h"

#include <algorithm>
#include <array>

#include <Windows.h>
#include <ShlObj.h>
#include <shlwapi.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Slipway.Core/Shell/ShellItems.h"

namespace skerry
{

namespace
{

std::vector<wil::com_ptr<IAssocHandler>> FindHandlers(const std::wstring& path)
{
    wil::com_ptr<IEnumAssocHandlers> handlers;
    std::vector<wil::com_ptr<IAssocHandler>> found;
    // Fails for types that nothing is registered for.
    if (FAILED(SHAssocEnumHandlers(PathFindExtensionW(path.c_str()), ASSOC_FILTER_RECOMMENDED, &handlers)))
    {
        return found;
    }
    wil::com_ptr<IAssocHandler> handler;
    while (handlers->Next(1, &handler, nullptr) == S_OK)
    {
        found.push_back(std::move(handler));
    }
    return found;
}

std::wstring IdOf(IAssocHandler& handler)
{
    wil::unique_cotaskmem_string id;
    return SUCCEEDED(handler.GetName(&id)) && id ? std::wstring{id.get()} : std::wstring{};
}

std::shared_ptr<const Thumbnail> LoadIcon(IAssocHandler& handler, int size)
{
    wil::unique_cotaskmem_string location;
    int index = 0;
    if (FAILED(handler.GetIconLocation(&location, &index)) || !location)
    {
        return nullptr;
    }
    // Apps from the store refer to an image in their package.
    if (location.get()[0] == L'@')
    {
        std::array<wchar_t, 1024> path{};
        if (FAILED(
                SHLoadIndirectString(location.get(), path.data(), static_cast<UINT>(path.size()), nullptr)))
        {
            return nullptr;
        }
        auto image = LoadThumbnail({.path = path.data(), .pixelSize = size});
        return image.HasValue() ? std::move(image).Value() : nullptr;
    }
    wil::unique_hicon icon;
    if (SHDefExtractIconW(location.get(), index, 0, &icon, nullptr, static_cast<UINT>(size)) != S_OK)
    {
        return nullptr;
    }
    ICONINFO info{};
    THROW_IF_WIN32_BOOL_FALSE(GetIconInfo(icon.get(), &info));
    const wil::unique_hbitmap mask{info.hbmMask};
    const wil::unique_hbitmap color{info.hbmColor};
    return color ? std::make_shared<const Thumbnail>(ReadBitmap(color.get())) : nullptr;
}

} // namespace

std::vector<ProgramChoice> FindPrograms(const std::wstring& path, int iconSize)
{
    std::vector<ProgramChoice> programs;
    for (const auto& handler : FindHandlers(path))
    {
        ProgramChoice program{.id = IdOf(*handler)};
        wil::unique_cotaskmem_string name;
        if (program.id.empty() || FAILED(handler->GetUIName(&name)) || !name)
        {
            continue;
        }
        program.name = name.get();
        // Some programs register themselves more than once.
        if (std::ranges::find(programs, program.name, &ProgramChoice::name) == programs.end())
        {
            program.icon = LoadIcon(*handler, iconSize);
            programs.push_back(std::move(program));
        }
    }
    return programs;
}

std::optional<slipway::FileError> OpenWithProgram(const std::wstring& path, const std::wstring& id)
{
    const auto file = slipway::CreateFileDataObject({path});
    if (!file.HasValue())
    {
        return file.Error();
    }
    for (const auto& handler : FindHandlers(path))
    {
        if (IdOf(*handler) == id)
        {
            const HRESULT result = handler->Invoke(file.Value().get());
            return FAILED(result) && result != HRESULT_FROM_WIN32(ERROR_CANCELLED)
                       ? std::optional{slipway::FileError::FromHresult(result, path)}
                       : std::nullopt;
        }
    }
    return slipway::FileError::FromWin32(ERROR_NO_ASSOCIATION, path);
}

} // namespace skerry
