#include "pch.h"
#include "Views/EntryDragging.h"

#include "Composition/UiThread.h"
#include "Controls/RepeaterElements.h"
#include "Language/Language.h"
#include "Shell/FileDragging.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

bool IsOnName(UIElement const& entry, ViewMode mode, Input::PointerRoutedEventArgs const& args)
{
    if (mode == ViewMode::Tiles)
    {
        return true;
    }
    // In rows, most of the space is empty. The first text is the name.
    for (const auto& child : entry.as<ItemContainer>().Child().as<Grid>().Children())
    {
        if (const auto name = child.try_as<TextBlock>())
        {
            return args.GetCurrentPoint(name).Position().X <= name.DesiredSize().Width;
        }
    }
    return true;
}

} // namespace

EntryDragging::EntryDragging(FolderTabs::Tab tab, ItemsView list, ErrorReporter& errors)
    : m_tab{std::move(tab)}, m_list{std::move(list)}, m_errors{errors}
{
}

void EntryDragging::Prepare(ItemsRepeater const& entries, ViewMode mode,
                            Input::PointerRoutedEventArgs const& args) const
{
    if (args.GetCurrentPoint(m_list).Properties().IsLeftButtonPressed())
    {
        return;
    }
    if (const auto entry = FindElementOf(entries, args.OriginalSource()))
    {
        entry.CanDrag(m_list.IsSelected(entries.GetElementIndex(entry)) || IsOnName(entry, mode, args));
    }
}

void EntryDragging::Start(UIElement const& entry, DragStartingEventArgs const& args) const
{
    m_errors.Guard(L"Dragging", [&] {
        const auto item = entry.as<FrameworkElement>().Tag().try_as<winrt::Skerry::FileItemViewModel>();
        // A double click opens the folder while the button is still down. Moving the mouse then drags an
        // entry that is no longer shown.
        uint32_t index = 0;
        if (!item || !m_tab->folder->Items().IndexOf(item, index))
        {
            args.Cancel(true);
            return;
        }
        if (!m_list.IsSelected(static_cast<int32_t>(index)))
        {
            SelectOnly(m_list, static_cast<int32_t>(index));
        }
        // WinUI hides from other programs which mouse button is pressed, and the Windows Explorer then asks
        // what to do with the files. Therefore Windows itself does the dragging, after this event is over.
        args.Cancel(true);
        entry.ReleasePointerCaptures();
        // False only if the window is closing.
        PostToUiThread(m_list.DispatcherQueue(),
                       [folder = m_tab->folder, paths = m_tab->files->Target().paths, &errors = m_errors] {
                           errors.Guard(L"Dragging", [&] {
                               if (const auto error = DragFiles(paths))
                               {
                                   folder->ShowNotice(std::format(L"{} {}", CurrentTexts().draggingFailed(),
                                                                  error->Message()));
                               }
                           });
                       });
    });
}

} // namespace skerry
