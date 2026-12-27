#include "pch.h"
#include "ViewModels/ClipboardText.h"

namespace skerry
{

using winrt::Windows::ApplicationModel::DataTransfer::Clipboard;
using winrt::Windows::ApplicationModel::DataTransfer::DataPackage;

void CopyText(std::wstring_view text)
{
    DataPackage data;
    data.SetText(text);
    Clipboard::SetContent(data);
    Clipboard::Flush();
}

} // namespace skerry
