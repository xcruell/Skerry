#include "pch.h"
#include "Views/StorageView.xaml.h"
#if __has_include("StorageView.g.cpp")
#include "StorageView.g.cpp"
#endif

#include "Domain/FileItemFormatter.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FileSize.h"
#include "Slipway/Controls/ChoiceButton.h"
#include "Slipway/Controls/PageClosing.h"
#include "Slipway/Controls/RightClick.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Views/EntryMenu.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using skerry::SpaceTree;

namespace
{

double ShareOf(uint64_t bytes, uint64_t around)
{
    return around == 0 ? 0 : 100.0 * static_cast<double>(bytes) / static_cast<double>(around);
}

} // namespace

StorageView::StorageView(skerry::FolderTabs::Tab tab, skerry::SpaceMeasurement& measurement,
                         slipway::WheelScrolling& scrolling, skerry::IconProvider& icons,
                         slipway::ErrorReporter& errors, std::function<void()> closePage)
    : m_tab{std::move(tab)}, m_measurement{measurement}, m_scrolling{scrolling}, m_icons{icons},
      m_errors{errors}, m_closePage{std::move(closePage)}
{
}

StorageView::~StorageView()
{
    // Nobody waits for the result any more. A finished one stays.
    m_measurement.Stop();
    if (m_timer)
    {
        m_timer.Stop();
    }
}

void StorageView::InitializeComponent()
{
    StorageViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    PageHeading().Text(texts.storageUse());
    const std::wstring& folder = m_measurement.Folder().Text();
    FolderText().Text(folder);
    ToolTipService::SetToolTip(FolderText(), box_value(hstring{folder}));
    HintText().Text(texts.storageHint());
    AgainIcon().Source(m_icons.Get(skerry::Icon::Refresh));
    Automation::AutomationProperties::SetName(AgainButton(), texts.refresh());
    ToolTipService::SetToolTip(AgainButton(), box_value(hstring{texts.refresh()}));
    AgainButton().Click(Guarded([](StorageView& self, auto&&, auto&&) {
        // The numbers of the folders belong to the previous tree.
        self.m_openFolders.clear();
        self.m_measurement.Restart();
        self.Follow();
    }));
    slipway::EnablePageClosing(*this, CloseButton(), m_errors, m_closePage);
    m_scrolling.Enable(RowScroller());
    ConnectLists();
    ConnectRows();
    Rows().ItemsSource(m_rows);

    constexpr std::chrono::milliseconds Interval{250};
    m_timer = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer();
    m_timer.Interval(Interval);
    m_timer.Tick(Guarded([](StorageView& self, auto&&, auto&&) {
        // Lines that change their place too often could not be clicked.
        constexpr int TicksPerUpdate = 4;
        self.Update(++self.m_ticks % TicksPerUpdate == 0);
    }));
    Follow();
}

void StorageView::ConnectLists()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto add = [&](const wchar_t* name, bool showsLargestFiles) {
        Lists().Children().Append(slipway::CreateChoiceButton(
            name, slipway::CreateText(name, L"SettingNameStyle"), m_showsLargestFiles == showsLargestFiles,
            m_errors, [weakSelf = get_weak(), showsLargestFiles] {
                if (const auto self = weakSelf.get())
                {
                    self->m_showsLargestFiles = showsLargestFiles;
                    self->ShowRows();
                }
            }));
    };
    add(texts.byFolder(), false);
    add(texts.largestFiles(), true);
}

void StorageView::ConnectRows()
{
    // Lines are reused. Every one gets the handlers only once, when it is created.
    Rows().ElementPrepared(
        [weakSelf = get_weak(), &errors = m_errors, connected = std::vector<weak_ref<Button>>{}](
            auto&&, ItemsRepeaterElementPreparedEventArgs const& args) mutable {
            const auto button = args.Element().as<Button>();
            if (std::ranges::any_of(connected, [&](const auto& known) { return known.get() == button; }))
            {
                return;
            }
            button.Click([weakSelf, &errors](Windows::Foundation::IInspectable const& sender, auto&&) {
                errors.Guard(L"Storage usage", [&] {
                    if (const auto self = weakSelf.get())
                    {
                        self->OnRowClicked(self->Rows().GetElementIndex(sender.as<UIElement>()));
                    }
                });
            });
            slipway::OnMenuRequested(button, errors,
                                     [weakSelf, weakButton = make_weak(button)](auto&&, auto position) {
                                         const auto self = weakSelf.get();
                                         const auto row = weakButton.get();
                                         if (self && row)
                                         {
                                             self->ShowMenu(self->Rows().GetElementIndex(row), row, position);
                                         }
                                     });
            connected.push_back(button);
        });
}

void StorageView::Follow()
{
    m_ticks = 0;
    m_timer.Start();
    Update(true);
}

void StorageView::Update(bool updatesRows)
{
    const SpaceTree::Totals totals = m_measurement.Tree()->Sum();
    ShowSum(totals);
    if (totals.isComplete)
    {
        m_timer.Stop();
    }
    if (updatesRows || totals.isComplete)
    {
        ShowRows();
    }
}

void StorageView::ShowSum(const SpaceTree::Totals& totals)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const std::wstring size = slipway::FormatSize(totals.bytes);
    const std::wstring files = skerry::FormatCount(totals.files);
    SumText().Text(totals.isComplete ? texts.measuredSpace(size, files, skerry::FormatCount(totals.folders))
                                     : texts.measuringSpace(size, files));
    UnreadableText().Text(texts.unreadableFolders(skerry::FormatCount(totals.unreadable)));
    UnreadableText().Visibility(totals.unreadable == 0 ? Visibility::Collapsed : Visibility::Visible);
}

void StorageView::ShowRows()
{
    std::vector<Row> rows = m_showsLargestFiles ? ReadLargestFiles() : ReadFolders();
    // Lines that stay are not replaced, so that they keep the focus.
    while (m_rows.Size() > rows.size())
    {
        m_rows.RemoveAtEnd();
    }
    for (uint32_t index = 0; index < rows.size(); ++index)
    {
        if (index < m_rows.Size())
        {
            get_self<SpaceRowViewModel>(m_rows.GetAt(index).as<Skerry::SpaceRowViewModel>())
                ->Update(std::move(rows[index]));
        }
        else
        {
            m_rows.Append(make<SpaceRowViewModel>(std::move(rows[index])));
        }
    }
}

std::vector<StorageView::Row> StorageView::ReadFolders() const
{
    std::vector<Row> rows;
    AddContent(rows, SpaceTree::Root, 0);
    return rows;
}

void StorageView::AddContent(std::vector<Row>& rows, size_t folder, int level) const
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const SpaceTree& tree = *m_measurement.Tree();
    const SpaceTree::FolderContent content = tree.Content(folder);
    const uint64_t around = tree.Find(folder).bytes;
    const Thickness indent{level * slipway::ThemeResource<double>(L"StorageLevelWidth"), 0, 0, 0};
    const auto addFile = [&](const SpaceTree::File& file) {
        rows.push_back(Describe(file, around));
        rows.back().indent = indent;
        // Every line around it already says where it lies.
        rows.back().detail.clear();
    };
    // Both have the largest ones first, and so does the common list.
    auto file = content.files.begin();
    for (const SpaceTree::Folder& child : content.folders)
    {
        for (; file != content.files.end() && file->bytes > child.bytes; ++file)
        {
            addFile(*file);
        }
        const bool isOpen = m_openFolders.contains(child.id);
        rows.push_back({.path = tree.PathOf(child.id).Text(),
                        .isFolder = true,
                        .folder = child.id,
                        .icon = m_icons.Get(skerry::Icon::Folder),
                        .name = child.name,
                        .detail = texts.fileCount(skerry::FormatCount(child.files)),
                        .size = slipway::FormatSize(child.bytes),
                        .share = ShareOf(child.bytes, around),
                        .indent = indent,
                        .canOpen = child.hasContent,
                        .isOpen = isOpen});
        if (isOpen)
        {
            AddContent(rows, child.id, level + 1);
        }
    }
    std::for_each(file, content.files.end(), addFile);
    if (content.smallFiles > 0)
    {
        rows.push_back({.icon = m_icons.Get(skerry::Icon::File),
                        .name = texts.smallFiles(skerry::FormatCount(content.smallFiles),
                                                 slipway::FormatSize(SpaceTree::SmallFile)),
                        .size = slipway::FormatSize(content.smallBytes),
                        .share = ShareOf(content.smallBytes, around),
                        .indent = indent});
    }
}

std::vector<StorageView::Row> StorageView::ReadLargestFiles() const
{
    const uint64_t all = m_measurement.Tree()->Sum().bytes;
    std::vector<Row> rows;
    for (const SpaceTree::File& file : m_measurement.Tree()->LargestFiles())
    {
        rows.push_back(Describe(file, all));
    }
    return rows;
}

StorageView::Row StorageView::Describe(const SpaceTree::File& file, uint64_t around) const
{
    const slipway::FolderPath folder = m_measurement.Tree()->PathOf(file.folder);
    const auto icon = m_icons.ForFile({.name = file.name});
    return {.path = folder.PathOf(file.name),
            .icon = icon ? icon : m_icons.Get(skerry::Icon::File),
            .name = file.name,
            .detail = folder.Text(),
            .size = slipway::FormatSize(file.bytes),
            .share = ShareOf(file.bytes, around)};
}

void StorageView::OnRowClicked(int32_t index)
{
    if (index < 0)
    {
        return;
    }
    const Row row = get_self<SpaceRowViewModel>(m_rows.GetAt(index).as<Skerry::SpaceRowViewModel>())->Shown();
    if (row.canOpen)
    {
        if (!m_openFolders.erase(row.folder))
        {
            m_openFolders.insert(row.folder);
        }
        ShowRows();
    }
}

void StorageView::ShowMenu(int32_t index, FrameworkElement const& owner,
                           std::optional<Windows::Foundation::Point> position)
{
    if (index < 0)
    {
        return;
    }
    const Row row = get_self<SpaceRowViewModel>(m_rows.GetAt(index).as<Skerry::SpaceRowViewModel>())->Shown();
    if (row.path.empty())
    {
        return;
    }
    skerry::ShowEntryMenu(*m_tab->commands, row.path, row.isFolder, m_icons, m_errors, owner, position,
                          DeleteCommand(row.path));
}

slipway::Command StorageView::DeleteCommand(const std::wstring& path)
{
    // Name and icon of the command that does the same with the selection of a folder.
    slipway::Command command = m_tab->commands->Find(skerry::CommandId::Delete);
    command.shortcut.reset();
    command.canExecute = [weakSelf = get_weak()] {
        const auto self = weakSelf.get();
        return self && self->m_measurement.Tree()->Sum().isComplete;
    };
    command.execute = [weakSelf = get_weak(), path] {
        const auto self = weakSelf.get();
        if (!self)
        {
            return;
        }
        self->m_tab->files->Recycle({path}, {[weakSelf, path](const slipway::FileOperationOutcome& outcome) {
                                                 if (const auto view = weakSelf.get())
                                                 {
                                                     view->OnDeleted(path, outcome);
                                                 }
                                             },
                                             [weakSelf](const std::wstring& problem) {
                                                 if (const auto view = weakSelf.get())
                                                 {
                                                     view->ProblemText().Text(problem);
                                                     view->ProblemText().Visibility(Visibility::Visible);
                                                 }
                                             }});
        self->ProblemText().Visibility(Visibility::Collapsed);
    };
    return command;
}

void StorageView::OnDeleted(const std::wstring& path, const slipway::FileOperationOutcome& outcome)
{
    const bool isGone = !outcome.error && !outcome.wasCancelled;
    // The user may have measured something else, or again, in the meantime.
    if (isGone && m_measurement.Tree()->Sum().isComplete)
    {
        m_measurement.Forget(path);
        Update(true);
    }
}

} // namespace winrt::Skerry::implementation
