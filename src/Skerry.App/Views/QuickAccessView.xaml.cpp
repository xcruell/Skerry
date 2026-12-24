#include "pch.h"
#include "Views/QuickAccessView.xaml.h"
#if __has_include("QuickAccessView.g.cpp")
#include "QuickAccessView.g.cpp"
#endif

#include "Controls/ChoiceButton.h"
#include "Controls/TileReordering.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"
#include "ViewModels/PinnedFolderViewModel.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using Primitives::ToggleButton;

namespace
{

std::wstring PathOf(ToggleButton const& row)
{
    // Bound to the path in the template.
    return std::wstring{unbox_value<hstring>(row.Tag())};
}

} // namespace

QuickAccessView::QuickAccessView(com_ptr<skerry::SidebarViewModel> sidebar, skerry::ErrorReporter& errors)
    : m_sidebar{std::move(sidebar)}, m_errors{errors}
{
}

void QuickAccessView::InitializeComponent()
{
    QuickAccessViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    Heading().Text(texts.quickAccess());
    TidyUpButton().Content(box_value(hstring{texts.tidyUp()}));
    ImportButton().Content(box_value(hstring{texts.importFromWindows()}));
    AddLayouts();
    ConnectRows();
    TidyUpButton().Click(
        Guarded([](QuickAccessView& self, auto&&, auto&&) { self.ToggleList(List::TidyUp); }));
    ImportButton().Click(
        Guarded([](QuickAccessView& self, auto&&, auto&&) { self.ToggleList(List::Import); }));
    ApplyButton().Click(Guarded([](QuickAccessView& self, auto&&, auto&&) { self.ApplyMarked(); }));
}

void QuickAccessView::AddLayouts()
{
    using skerry::QuickAccessLayout;
    const skerry::Texts& texts = skerry::CurrentTexts();
    for (const auto& [layout, name] : {std::pair{QuickAccessLayout::SmallTiles, texts.smallTiles()},
                                       std::pair{QuickAccessLayout::Tiles, texts.tiles()},
                                       std::pair{QuickAccessLayout::LargeTiles, texts.largeTiles()},
                                       std::pair{QuickAccessLayout::List, texts.list()},
                                       std::pair{QuickAccessLayout::Icons, texts.iconsOnly()}})
    {
        const auto choice =
            skerry::CreateChoiceButton(name, box_value(hstring{name}), layout == m_sidebar->Layout(),
                                       m_errors, [sidebar = m_sidebar, layout] { sidebar->Layout(layout); });
        choice.Width(skerry::ThemeResource<double>(L"WideChoiceWidth"));
        LayoutChoices().Children().Append(choice);
    }
}

void QuickAccessView::ConnectRows()
{
    const auto toggle =
        Guarded([](QuickAccessView& self, Windows::Foundation::IInspectable const& sender, auto&&) {
            const auto row = sender.as<ToggleButton>();
            if (row.IsChecked().Value())
            {
                self.m_marked.insert(PathOf(row));
            }
            else
            {
                self.m_marked.erase(PathOf(row));
            }
            self.UpdateTexts();
        });
    // Rows are reused. Every one gets the handler only once, when it is created.
    FolderRows().ElementPrepared(Guarded([toggle](QuickAccessView& self, auto&&,
                                                  ItemsRepeaterElementPreparedEventArgs const& args) {
        const auto row = args.Element().as<ToggleButton>();
        row.IsChecked(self.m_marked.contains(PathOf(row)));
        if (std::ranges::none_of(self.m_connectedRows, [&](const auto& known) { return known.get() == row; }))
        {
            row.Click(toggle);
            self.m_connectedRows.push_back(row);
        }
    }));
    skerry::EnableTileReordering(
        FolderRows(), m_errors,
        [weakSelf = get_weak()](int32_t from, int32_t to) {
            const auto self = weakSelf.get();
            if (!self)
            {
                return;
            }
            if (self->m_list == List::TidyUp)
            {
                self->m_sidebar->MovePinnedFolder(static_cast<uint32_t>(from), static_cast<uint32_t>(to));
                return;
            }
            // They are imported in the order in which they are shown.
            const auto folder = self->m_folders.GetAt(static_cast<uint32_t>(from));
            self->m_folders.RemoveAt(static_cast<uint32_t>(from));
            self->m_folders.InsertAt(static_cast<uint32_t>(to), folder);
        },
        [weakSelf = get_weak()] {
            const auto self = weakSelf.get();
            if (self && self->m_list == List::TidyUp)
            {
                self->m_sidebar->SavePinnedFolders();
            }
        });
}

void QuickAccessView::ToggleList(List list)
{
    if (m_list == list)
    {
        CloseList();
    }
    else if (list == List::TidyUp)
    {
        ShowList(list, m_sidebar->PinnedFolders());
    }
    else
    {
        m_sidebar->FindImportableFolders([weakSelf = get_weak()](skerry::SidebarViewModel::ItemList folders) {
            if (const auto self = weakSelf.get())
            {
                self->ShowList(List::Import, folders);
            }
        });
    }
}

void QuickAccessView::ShowList(List list, skerry::SidebarViewModel::ItemList folders)
{
    m_list = list;
    m_folders = folders;
    m_marked.clear();
    FolderRows().ItemsSource(folders);
    ListPanel().Visibility(Visibility::Visible);
    UpdateTexts();
}

void QuickAccessView::CloseList()
{
    m_list = List::None;
    m_folders = nullptr;
    m_marked.clear();
    FolderRows().ItemsSource(nullptr);
    ListPanel().Visibility(Visibility::Collapsed);
}

void QuickAccessView::ApplyMarked()
{
    if (m_list == List::TidyUp)
    {
        for (const std::wstring& path : std::exchange(m_marked, {}))
        {
            m_sidebar->UnpinFolder(path);
        }
        UpdateTexts();
        return;
    }
    std::vector<skerry::PinnedFolder> folders;
    for (const auto& entry : m_folders)
    {
        const auto& folder =
            get_self<PinnedFolderViewModel>(entry.as<Skerry::PinnedFolderViewModel>())->Folder();
        if (m_marked.contains(folder.path))
        {
            folders.push_back(folder);
        }
    }
    m_sidebar->PinFolders(folders);
    CloseList();
}

void QuickAccessView::UpdateTexts()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const bool isEmpty = m_folders.Size() == 0;
    const bool isImport = m_list == List::Import;
    ListHint().Text(isImport ? (isEmpty ? texts.nothingToImport() : texts.importHint())
                             : (isEmpty ? texts.noPinnedFolders() : texts.tidyUpHint()));
    ApplyButton().Content(box_value(hstring{isImport ? texts.importMarked() : texts.removeMarked()}));
    ApplyButton().Visibility(isEmpty ? Visibility::Collapsed : Visibility::Visible);
    ApplyButton().IsEnabled(!m_marked.empty());
}

} // namespace winrt::Skerry::implementation
