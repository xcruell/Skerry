#include "pch.h"
#include "Views/ContextMenu.h"

#include "Shell/NewFileTypes.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Language/Texts.h"
#include "Slipway/Themes/PictureBitmap.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer;
using winrt::Microsoft::UI::Xaml::FrameworkElement;
using winrt::Microsoft::UI::Xaml::Controls::MenuFlyoutItem;
using winrt::Microsoft::UI::Xaml::Controls::MenuFlyoutSeparator;
using winrt::Microsoft::UI::Xaml::Controls::MenuFlyoutSubItem;
using winrt::Windows::Foundation::Point;

namespace
{

constexpr const wchar_t* ErrorContext = L"Context menu";
// Most programs answer faster. A menu that appears later than this feels slow.
constexpr std::chrono::milliseconds LongestWait{150};
constexpr double IconSize = 20;
// What acts on the selected entries. In the usual order, like the next one.
constexpr std::pair<MenuEntry, slipway::CommandName> SelectionCommands[]{
    {MenuEntry::Cut, CommandId::Cut},
    {MenuEntry::Copy, CommandId::Copy},
    {MenuEntry::Rename, CommandId::Rename},
    {MenuEntry::Delete, CommandId::Delete},
    {MenuEntry::Preview, CommandId::Preview},
    {MenuEntry::CreateLink, CommandId::CreateLink},
    {MenuEntry::PackAsZip, CommandId::PackAsZip},
    {MenuEntry::Unpack, CommandId::Unpack},
};
// What acts on the entry, or the tile, that was clicked.
constexpr std::pair<MenuEntry, slipway::CommandName> TargetCommands[]{
    {MenuEntry::ShowInFolder, CommandId::ShowInFolder},
    {MenuEntry::Open, CommandId::Open},
    {MenuEntry::OpenInNewTab, CommandId::OpenInNewTab},
    {MenuEntry::OpenBeside, CommandId::OpenBeside},
    {MenuEntry::OpenInCalloo, CommandId::OpenInCalloo},
    {MenuEntry::OpenInMirrie, CommandId::OpenInMirrie},
    {MenuEntry::EditInTystie, CommandId::EditInTystie},
    {MenuEntry::RunAsAdministrator, CommandId::RunAsAdministrator},
    {MenuEntry::ShowTarget, CommandId::ShowTarget},
    {MenuEntry::Eject, CommandId::Eject},
    {MenuEntry::DisconnectDrive, CommandId::DisconnectDrive},
    {MenuEntry::Pin, CommandId::Pin},
    {MenuEntry::Pin, CommandId::Unpin},
    {MenuEntry::AddToHub, CommandId::AddToHub},
    {MenuEntry::ChangeLook, CommandId::ChangeLook},
    {MenuEntry::CopyPath, CommandId::CopyPath},
    {MenuEntry::StorageUse, CommandId::StorageUse},
    {MenuEntry::FindDuplicates, CommandId::FindDuplicates},
    {MenuEntry::CompareFolders, CommandId::CompareFolders},
    {MenuEntry::Properties, CommandId::Properties},
};

winrt::Windows::Graphics::PointInt32 ScreenPosition(FrameworkElement const& owner,
                                                    std::optional<Point> position)
{
    const Point local = position.value_or(Point{0, static_cast<float>(owner.ActualHeight())});
    const Point inWindow = owner.TransformToVisual(nullptr).TransformPoint(local);
    return owner.XamlRoot().CoordinateConverter().ConvertLocalToScreen(inWindow);
}

// Other programs offer different entries for each kind.
std::wstring KindOf(const ActionTarget& target)
{
    if (target.isBackground)
    {
        return L"background";
    }
    if (target.paths.size() > 1)
    {
        return L"several";
    }
    if (target.isFolder)
    {
        return slipway::IsRoot(target.paths.front()) ? L"drive" : L"folder";
    }
    const std::wstring name = slipway::NameIn(target.paths.front());
    const size_t dot = name.rfind(L'.');
    std::wstring extension = dot == std::wstring::npos ? std::wstring{L"file"} : name.substr(dot);
    CharLowerW(extension.data());
    return extension;
}

std::vector<ContextMenu::NewFile> FindNewFiles(int iconSize)
{
    std::vector<ContextMenu::NewFile> files;
    for (slipway::NewFileType& type : ReadNewFileTypes())
    {
        auto icon = LoadTypeIcon(type.extension, iconSize);
        files.push_back({std::move(type), icon.HasValue() ? std::move(icon).Value() : nullptr});
    }
    return files;
}

} // namespace

// A menu from the right click until it is closed. Appears as soon as all entries are known, but at the latest
// after LongestWait. What comes later gets the place that was kept for it.
class OpeningMenu : public winrt::implements<OpeningMenu, winrt::Windows::Foundation::IInspectable>
{
public:
    OpeningMenu(ContextMenuKind kind, ContextMenu::Services& services, const CommandRegistry& commands,
                ActionTarget target, bool isExtended, FrameworkElement const& owner,
                std::optional<Point> position)
        : m_kind{kind}, m_services{services}, m_commands{commands}, m_target{std::move(target)},
          m_isExtended{isExtended}, m_owner{owner}, m_position{position},
          m_menu{services.icons, services.errors}
    {
    }

    ~OpeningMenu()
    {
        if (m_timer)
        {
            m_timer.Stop();
        }
    }

    void Begin()
    {
        if (m_kind == ContextMenuKind::Entries)
        {
            AddQuickActions();
        }
        m_first = m_menu.Size();
        AddOwnEntries();
        m_classicMenu = m_menu.CreateEntry(ForTarget(CommandId::ClassicMenu));
        m_classicSeparator = slipway::CommandMenu::CreateSeparator();
        ReadForeignEntries();
        if (m_missing == 0)
        {
            Show();
            return;
        }
        m_timer = m_owner.DispatcherQueue().CreateTimer();
        m_timer.Interval(LongestWait);
        m_timer.IsRepeating(false);
        m_timer.Tick([weakSelf = get_weak()](auto&&, auto&&) {
            if (const auto self = weakSelf.get())
            {
                self->m_services.errors.Guard(ErrorContext, [&] { self->Show(); });
            }
        });
        m_timer.Start();
    }

private:
    [[nodiscard]] const slipway::Command& Find(slipway::CommandName id) const
    {
        return m_commands.Find(id);
    }

    [[nodiscard]] slipway::Command ForTarget(slipway::CommandName id) const
    {
        return m_commands.ForTarget(id, m_target);
    }

    [[nodiscard]] int PixelIconSize() const
    {
        return static_cast<int>(std::lround(IconSize * m_owner.XamlRoot().RasterizationScale()));
    }

    // Returns a function for another thread, which passes its result to use on the UI thread. The menu waits
    // for it.
    template <typename Value, typename Use> [[nodiscard]] std::function<void(Value)> Await(Use use)
    {
        ++m_missing;
        return [weakSelf = get_weak(), &errors = m_services.errors, dispatcher = m_owner.DispatcherQueue(),
                use = std::move(use)](Value value) {
            slipway::PostToUiThread(dispatcher, [weakSelf, &errors, use, value = std::move(value)] {
                if (const auto self = weakSelf.get())
                {
                    errors.Guard(ErrorContext, [&] {
                        use(*self, value);
                        if (--self->m_missing == 0)
                        {
                            self->Show();
                        }
                    });
                }
            });
        };
    }

    void AddOwn(MenuEntry entry, slipway::CommandMenu::Element const& element)
    {
        m_own[MenuOptions::Describe(entry).id].push_back(element);
    }

    [[nodiscard]] bool IsWanted(MenuEntry entry) const
    {
        return m_services.options.IsVisible(MenuOptions::Describe(entry).id);
    }

    void AddCommand(MenuEntry entry, const slipway::Command& command)
    {
        if (IsWanted(entry) && command.canExecute())
        {
            AddOwn(entry, m_menu.CreateEntry(command));
        }
    }

    [[nodiscard]] slipway::Command QuickCommand(MenuEntry entry) const
    {
        const auto hasEntry = [entry](const auto& command) { return command.first == entry; };
        const auto selection = std::ranges::find_if(SelectionCommands, hasEntry);
        if (selection != std::end(SelectionCommands))
        {
            return Find(selection->second);
        }
        // Pinning has two commands, of which one is possible at a time.
        std::optional<slipway::Command> found;
        for (const auto& [own, id] : TargetCommands)
        {
            if (own == entry && !(found && found->canExecute()))
            {
                found = ForTarget(id);
            }
        }
        FAIL_FAST_IF(!found);
        return *found;
    }

    void AddQuickActions()
    {
        std::vector<slipway::Command> commands;
        std::ranges::transform(m_services.options.QuickEntries(), std::back_inserter(commands),
                               [this](MenuEntry entry) { return QuickCommand(entry); });
        if (m_services.options.ShowsQuickEntries() && !commands.empty())
        {
            m_menu.AddQuickActions(commands);
            m_menu.Append(slipway::CommandMenu::CreateSeparator());
        }
    }

    void AddOwnEntries()
    {
        const Texts& texts = CurrentTexts();
        if (m_kind == ContextMenuKind::Folder)
        {
            AddNewFiles();
            // Stay visible while they are not available, because the empty area always has them.
            for (const auto& [entry, id] :
                 {std::pair{MenuEntry::Paste, CommandId::Paste}, std::pair{MenuEntry::Undo, CommandId::Undo},
                  std::pair{MenuEntry::Refresh, CommandId::Refresh},
                  std::pair{MenuEntry::BulkRename, CommandId::BulkRename}})
            {
                if (IsWanted(entry))
                {
                    AddOwn(entry, m_menu.CreateEntry(Find(id)));
                }
            }
            if (IsWanted(MenuEntry::View))
            {
                AddOwn(MenuEntry::View,
                       m_menu.CreateOptions(texts.view(), Icon::View,
                                            {{Find(CommandId::ViewTiles), Find(CommandId::ViewList),
                                              Find(CommandId::ViewDetails)},
                                             {Find(CommandId::ShowHiddenFiles)}}));
            }
            if (IsWanted(MenuEntry::Sort))
            {
                AddOwn(MenuEntry::Sort,
                       m_menu.CreateOptions(
                           texts.sort(), Icon::Sort,
                           {{Find(CommandId::SortByName), Find(CommandId::SortByModified),
                             Find(CommandId::SortByType), Find(CommandId::SortBySize)},
                            {Find(CommandId::SortAscending), Find(CommandId::SortDescending)}}));
            }
        }
        if (m_kind == ContextMenuKind::Entries)
        {
            for (const auto& [entry, id] : SelectionCommands)
            {
                AddCommand(entry, Find(id));
            }
            // For a single entry, it would mean the whole folder.
            if (m_target.paths.size() > 1)
            {
                AddCommand(MenuEntry::BulkRename, Find(CommandId::BulkRename));
            }
        }
        for (const auto& [entry, id] : TargetCommands)
        {
            AddCommand(entry, ForTarget(id));
        }
        AddTerminals();
        AddPrograms();
    }

    void AddTerminals()
    {
        const slipway::Command open = ForTarget(CommandId::OpenTerminal);
        if (!IsWanted(MenuEntry::OpenTerminal) || !open.canExecute())
        {
            return;
        }
        const MenuFlyoutSubItem group = m_menu.CreateGroup(open.name, m_services.icons.Get(Icon::Terminal));
        std::vector<Terminal> terminals{Terminal::CommandPrompt, Terminal::PowerShell};
        // It cannot be told the folder safely when it runs as administrator.
        if (!m_isExtended && HasWindowsTerminal())
        {
            terminals.push_back(Terminal::WindowsTerminal);
        }
        for (const Terminal terminal : terminals)
        {
            group.Items().Append(
                m_menu.CreateEntry(m_commands.ForTerminal(terminal, m_isExtended, m_target)));
        }
        AddOwn(MenuEntry::OpenTerminal, group);
    }

    void AddNewFiles()
    {
        if (!IsWanted(MenuEntry::New))
        {
            return;
        }
        const MenuFlyoutSubItem group =
            m_menu.CreateGroup(CurrentTexts().newEntry(), m_services.icons.Get(Icon::Add));
        group.Items().Append(m_menu.CreateEntry(Find(CommandId::NewFolder)));
        group.Items().Append(slipway::CommandMenu::CreateSeparator());
        AddOwn(MenuEntry::New, group);
        if (m_services.newFiles)
        {
            FillNewFiles(group);
            return;
        }
        m_services.thread.Post(
            [size = PixelIconSize(),
             found = Await<std::vector<ContextMenu::NewFile>>([group](OpeningMenu& self, auto files) {
                 self.m_services.newFiles =
                     std::make_shared<const std::vector<ContextMenu::NewFile>>(std::move(files));
                 self.FillNewFiles(group);
             })] { found(FindNewFiles(size)); });
    }

    void FillNewFiles(MenuFlyoutSubItem const& group) const
    {
        for (const auto& [type, icon] : *m_services.newFiles)
        {
            slipway::Command command = m_commands.ForNewFile(type);
            command.image = m_services.icons.ForFile({.name = L"a" + type.extension});
            if (!command.image && icon)
            {
                command.image = slipway::CreateBitmap(*icon);
            }
            group.Items().Append(m_menu.CreateEntry(command));
        }
    }

    void AddPrograms()
    {
        slipway::Command choose = ForTarget(CommandId::OpenWith);
        if (!IsWanted(MenuEntry::OpenWith) || !choose.canExecute())
        {
            return;
        }
        const MenuFlyoutSubItem group = m_menu.CreateGroup(choose.name, m_services.icons.Get(Icon::OpenWith));
        choose.name = CurrentTexts().chooseProgram();
        group.Items().Append(m_menu.CreateEntry(choose));
        AddOwn(MenuEntry::OpenWith, group);
        m_commands.Actions().FindPrograms(
            m_target, PixelIconSize(),
            Await<std::vector<ProgramChoice>>(
                [group](OpeningMenu& self, const std::vector<ProgramChoice>& programs) {
                    uint32_t position = 0;
                    for (const ProgramChoice& program : programs)
                    {
                        group.Items().InsertAt(position++, self.m_menu.CreateEntry(self.m_commands.ForProgram(
                                                               program, self.m_target)));
                    }
                    if (!programs.empty())
                    {
                        group.Items().InsertAt(position, slipway::CommandMenu::CreateSeparator());
                    }
                }));
    }

    void ReadForeignEntries()
    {
        // Windows has no common menu for entries of different folders.
        if (!m_services.options.ShowsForeignEntries() || !m_commands.Actions().HasOneFolder(m_target))
        {
            return;
        }
        m_waitsForForeign = true;
        m_commands.Actions().FindForeignEntries(
            m_target,
            Await<std::vector<ForeignEntry>>([](OpeningMenu& self, std::vector<ForeignEntry> entries) {
                if (self.ForTarget(CommandId::RunAsAdministrator).canExecute())
                {
                    // Skerry offers it itself then.
                    std::erase_if(entries, [](const ForeignEntry& entry) { return entry.verb == L"runas"; });
                }
                self.m_waitsForForeign = false;
                self.m_services.options.Remember(entries, KindOf(self.m_target));
                for (const ForeignEntry& entry : entries)
                {
                    const std::wstring id = MenuOptions::IdOf(entry);
                    if (!entry.isSeparator && self.m_services.options.IsVisible(id))
                    {
                        self.m_foreign[id].push_back(self.CreateForeign(entry));
                    }
                }
                if (self.m_isShown)
                {
                    self.Arrange();
                }
            }));
    }

    [[nodiscard]] slipway::CommandMenu::Element CreateForeign(const ForeignEntry& entry) const
    {
        if (entry.isSeparator)
        {
            return slipway::CommandMenu::CreateSeparator();
        }
        const slipway::Command command = m_commands.ForForeignEntry(entry);
        if (entry.children.empty())
        {
            return m_menu.CreateEntry(command);
        }
        const MenuFlyoutSubItem group = m_menu.CreateGroup(entry.text, command.image);
        group.IsEnabled(entry.isEnabled);
        for (const ForeignEntry& child : entry.children)
        {
            group.Items().Append(CreateForeign(child));
        }
        return group;
    }

    // An entry that will probably come. It has the same height, so that nothing moves below the mouse.
    [[nodiscard]] slipway::CommandMenu::Element CreatePlaceholder(const MenuOptions::Listed& entry) const
    {
        return m_menu.CreateEntry({.name = entry.name,
                                   .canExecute = [] { return false; },
                                   .execute = [] {},
                                   .isChecked = [] { return false; }});
    }

    void AppendEntry(std::vector<slipway::CommandMenu::Element>& elements,
                     const MenuOptions::Listed& entry) const
    {
        const auto& known = entry.own ? m_own : m_foreign;
        if (const auto found = known.find(entry.id); found != known.end())
        {
            elements.insert(elements.end(), found->second.begin(), found->second.end());
        }
        else if (!entry.own && m_waitsForForeign && m_services.options.IsVisible(entry.id) &&
                 std::ranges::find(entry.targets, KindOf(m_target)) != entry.targets.end())
        {
            elements.push_back(CreatePlaceholder(entry));
        }
    }

    // One line between entries is enough, and none belongs to the ends.
    static void AppendSeparator(std::vector<slipway::CommandMenu::Element>& elements)
    {
        if (!elements.empty() && !elements.back().try_as<MenuFlyoutSeparator>())
        {
            elements.push_back(slipway::CommandMenu::CreateSeparator());
        }
    }

    static void TrimSeparator(std::vector<slipway::CommandMenu::Element>& elements)
    {
        if (!elements.empty() && elements.back().try_as<MenuFlyoutSeparator>())
        {
            elements.pop_back();
        }
    }

    // A group of the user. It stays the same while the menu is open.
    void AppendGroup(std::vector<slipway::CommandMenu::Element>& elements, const std::wstring& id,
                     std::vector<slipway::CommandMenu::Element> children)
    {
        TrimSeparator(children);
        if (children.empty())
        {
            return;
        }
        auto [found, isNew] = m_groups.try_emplace(id, nullptr);
        if (isNew)
        {
            found->second =
                m_menu.CreateGroup(m_services.options.GroupName(id), m_services.icons.Get(Icon::MenuGroup));
        }
        const auto items = found->second.Items();
        items.Clear();
        for (const slipway::CommandMenu::Element& child : children)
        {
            items.Append(child);
        }
        elements.push_back(found->second);
    }

    void Arrange()
    {
        std::map<std::wstring, MenuOptions::Listed> entries;
        for (MenuOptions::Listed& entry : m_services.options.All())
        {
            entries.emplace(entry.id, std::move(entry));
        }
        std::vector<slipway::CommandMenu::Element> elements;
        std::vector<slipway::CommandMenu::Element> children;
        std::vector<slipway::CommandMenu::Element>* current = &elements;
        for (const MenuItem& item : m_services.options.Layout())
        {
            switch (item.kind)
            {
            case MenuItemKind::Entry:
                AppendEntry(*current, entries.at(item.id));
                break;
            case MenuItemKind::Separator:
                AppendSeparator(*current);
                break;
            case MenuItemKind::GroupStart:
                children.clear();
                current = &children;
                break;
            case MenuItemKind::GroupEnd:
                current = &elements;
                AppendGroup(elements, item.id, std::move(children));
                break;
            }
        }
        TrimSeparator(elements);
        if (!elements.empty())
        {
            elements.push_back(m_classicSeparator);
        }
        elements.push_back(m_classicMenu);
        m_menu.Arrange(m_first, elements);
    }

    void Show()
    {
        if (m_timer)
        {
            m_timer.Stop();
        }
        // The folder may have changed while the menu was waiting.
        if (std::exchange(m_isShown, true) || !m_owner.IsLoaded())
        {
            return;
        }
        Arrange();
        m_menu.Show(m_owner, m_position);
    }

    ContextMenuKind m_kind;
    ContextMenu::Services& m_services;
    const CommandRegistry& m_commands;
    ActionTarget m_target;
    // The user has held the shift key.
    bool m_isExtended;
    FrameworkElement m_owner;
    std::optional<Point> m_position;
    slipway::CommandMenu m_menu;
    // Where the entries begin that the user can arrange.
    uint32_t m_first{};
    // By id. One id may stand for several entries.
    std::map<std::wstring, std::vector<slipway::CommandMenu::Element>> m_own;
    std::map<std::wstring, std::vector<slipway::CommandMenu::Element>> m_foreign;
    std::map<std::wstring, MenuFlyoutSubItem> m_groups;
    slipway::CommandMenu::Element m_classicMenu{nullptr};
    slipway::CommandMenu::Element m_classicSeparator{nullptr};
    // How many answers from other threads are still to come.
    int m_missing{};
    bool m_waitsForForeign{};
    bool m_isShown{};
    DispatcherQueueTimer m_timer{nullptr};
};

ContextMenu::ContextMenu(MenuOptions& options, slipway::ShellThread& thread, IconProvider& icons,
                         slipway::ErrorReporter& errors)
    : m_services{options, thread, icons, errors, nullptr}
{
}

ContextMenu::~ContextMenu() = default;

void ContextMenu::Show(ContextMenuKind kind, const CommandRegistry& commands, ActionTarget target,
                       FrameworkElement const& owner, std::optional<Point> position)
{
    target.menuPosition = ScreenPosition(owner, position);
    const bool isExtended = GetKeyState(VK_SHIFT) < 0;
    m_menu = winrt::make_self<OpeningMenu>(kind, m_services, commands, std::move(target), isExtended, owner,
                                           position);
    m_menu->Begin();
}

} // namespace skerry
