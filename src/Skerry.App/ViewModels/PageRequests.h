#pragma once

#include "Slipway.Core/Domain/FolderPath.h"

namespace skerry
{

// Pages and dialogs that commands open. The window sets all of them before anybody can use them.
struct PageRequests
{
    std::function<void()> showThisPc;
    std::function<void()> showQuickAccess;
    // Opens the folder of the service instead if there is only one.
    std::function<void()> showCloudFolders;
    std::function<void(slipway::FolderPath folder)> showStorage;
    std::function<void()> showRecycleBin;
    std::function<void(slipway::FolderPath folder)> findDuplicates;
    std::function<void(slipway::FolderPath left, slipway::FolderPath right)> compareFolders;
    std::function<void()> connectNetworkDrive;
};

} // namespace skerry
