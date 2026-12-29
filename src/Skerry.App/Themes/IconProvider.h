#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway.Core/Domain/FileItem.h"
#include "Domain/FolderLook.h"
#include "Slipway.Core/Platform/IconStore.h"
#include "Slipway/Themes/IconProvider.h"
#include "Themes/Icons.h"

namespace skerry
{

// Adds the icons of files and folders, and those of the user.
class IconProvider : public slipway::IconProvider
{
public:
    // own contains the images that the user has added, and the icons of websites.
    IconProvider(const slipway::IconStore& own, slipway::ErrorReporter& errors) noexcept;

    // The icon for the type of a file. If Tystie or another sibling opens it by default, that is the one of
    // that program. Null if Skerry has none, then the shell provides one.
    [[nodiscard]] ImageSource ForFile(const slipway::FileItem& file);
    // The user may have chosen other standard programs in the meantime.
    void AskForSiblingsAgain();
    // For lists that do not ask the shell. Never null.
    [[nodiscard]] ImageSource ForEntry(const slipway::FileItem& entry);
    // The icon of a folder that the user has changed.
    [[nodiscard]] ImageSource ForFolder(const FolderLook& look);
    // An image that the user has added, or the icon of a website. Null if there is none with this name.
    [[nodiscard]] ImageSource ForOwnImage(const std::wstring& name);
    // Whether such an image is only black or white, so that it needs a background of its own.
    [[nodiscard]] bool NeedsPlate(const std::wstring& name);

private:
    [[nodiscard]] ImageSource Draw(const FolderLook& look);
    // Null if the image cannot be read.
    [[nodiscard]] ImageSource WithOutline(const std::wstring& name, const IconOutline& outline);

    const slipway::IconStore& m_own;
    slipway::ErrorReporter& m_errors;

    // By extension. Null if none of them opens it.
    std::map<std::wstring, ImageSource, std::less<>> m_ofSiblings;
    // By path, color and width of the line.
    std::map<std::tuple<std::wstring, uint32_t, double>, ImageSource> m_outlined;
    // By path.
    std::map<std::wstring, bool, std::less<>> m_needingPlate;
    // By color, symbol and whether it has a plate. Many folders may look the same.
    std::map<std::tuple<std::optional<uint32_t>, std::wstring, bool>, ImageSource> m_folders;
};

} // namespace skerry
