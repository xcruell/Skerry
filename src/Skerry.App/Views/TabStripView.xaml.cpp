#include "pch.h"
#include "Views/TabStripView.xaml.h"
#if __has_include("TabStripView.g.cpp")
#include "TabStripView.g.cpp"
#endif

#include "Controls/MiddleClick.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using skerry::ThemeResource;

namespace
{

constexpr const wchar_t* ErrorContext = L"Tabs";

} // namespace

TabStripView::TabStripView(com_ptr<skerry::FolderTabs> tabs, skerry::IconProvider& icons,
                           skerry::FolderLooks& looks, skerry::ErrorReporter& errors)
    : m_tabs{std::move(tabs)}, m_icons{icons}, m_looks{looks}, m_errors{errors}
{
}

TabStripView::~TabStripView()
{
    m_tabs->Changed(m_tabsChanged);
    m_looks.Changed(m_looksChanged);
}

void TabStripView::InitializeComponent()
{
    TabStripViewT::InitializeComponent();
    const skerry::Command& newTab = m_tabs->Active()->commands->Find(skerry::CommandId::NewTab);
    Image icon;
    icon.Source(m_icons.Get(newTab.icon.value()));
    icon.Width(ThemeResource<double>(L"ToolbarIconSize"));
    icon.Height(ThemeResource<double>(L"ToolbarIconSize"));
    NewTabButton().Content(icon);
    Automation::AutomationProperties::SetName(NewTabButton(), newTab.name);
    ToolTipService::SetToolTip(NewTabButton(),
                               box_value(std::format(L"{} ({})", newTab.name, newTab.shortcut->Text())));
    // Not connected to the command itself, because that belongs to a tab that may be closed.
    NewTabButton().Click([tabs = m_tabs, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] { tabs->OpenHome(); });
    });

    skerry::EnableFileDrop(
        Root(), DropFrame(), m_errors,
        [weakSelf = get_weak()](DragEventArgs const& args, const skerry::DraggedFiles& files) {
            const auto self = weakSelf.get();
            return self ? self->OfferDrop(args, files) : std::nullopt;
        });
    const auto update = [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(ErrorContext, [&] { self->Update(); });
        }
    };
    m_tabsChanged = m_tabs->Changed(update);
    m_looksChanged = m_looks.Changed(update);
    Update();
}

void TabStripView::Update()
{
    if (!std::ranges::equal(m_headers, m_tabs->All(), {}, &Header::tab))
    {
        CreateHeaders();
    }
    for (const Header& header : m_headers)
    {
        const skerry::FolderPath& folder = header.tab->folder->Folder();
        const hstring name{folder.Name()};
        const bool isActive = header.tab == m_tabs->Active();
        const auto ownIcon = m_looks.OwnIcon(folder.Text());
        header.icon.Source(ownIcon ? ownIcon : m_icons.Get(skerry::Icon::Folder));
        if (header.name.Text() != name)
        {
            header.name.Text(name);
            ToolTipService::SetToolTip(header.button, box_value(folder.Text()));
        }
        const skerry::Texts& texts = skerry::CurrentTexts();
        Automation::AutomationProperties::SetName(header.button, isActive ? texts.activeTab(folder.Name())
                                                                          : texts.tab(folder.Name()));
        // The tab on the other side of the split view is visible as well.
        const bool isBeside = header.tab == m_tabs->Beside();
        header.activePlate.Visibility(isActive || isBeside ? Visibility::Visible : Visibility::Collapsed);
        header.activePlate.Opacity(isActive ? 1 : ThemeResource<double>(L"ChoicePlateOpacity"));
    }
}

void TabStripView::CreateHeaders()
{
    std::vector<Header> headers;
    const auto newTabButton = NewTabButton();
    TabHost().Children().Clear();
    TabHost().ColumnDefinitions().Clear();
    for (const auto& tab : m_tabs->All())
    {
        const auto known = std::ranges::find(m_headers, tab, &Header::tab);
        headers.push_back(known != m_headers.end() ? *known : CreateHeader(tab));

        // All tabs share the space evenly, as soon as it is not enough for their full width.
        ColumnDefinition column;
        column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        column.MaxWidth(ThemeResource<double>(L"TabMaxWidth"));
        TabHost().ColumnDefinitions().Append(column);
        Grid::SetColumn(headers.back().element, static_cast<int32_t>(headers.size()) - 1);
        TabHost().Children().Append(headers.back().element);
    }
    ColumnDefinition buttonColumn;
    buttonColumn.Width(GridLengthHelper::Auto());
    TabHost().ColumnDefinitions().Append(buttonColumn);
    Grid::SetColumn(newTabButton, static_cast<int32_t>(headers.size()));
    TabHost().Children().Append(newTabButton);
    m_headers = std::move(headers);
}

TabStripView::Header TabStripView::CreateHeader(const skerry::FolderTabs::Tab& tab)
{
    const auto element =
        Resources().Lookup(box_value(L"TabTemplate")).as<DataTemplate>().LoadContent().as<Grid>();
    // The structure of TabTemplate.
    const auto button = element.Children().GetAt(0).as<Button>();
    const auto closeButton = element.Children().GetAt(1).as<Button>();
    Automation::AutomationProperties::SetName(closeButton, skerry::CurrentTexts().closeTab());
    const auto content = button.Content().as<Grid>().Children();
    const auto label = content.GetAt(1).as<Grid>().Children();

    const auto activate = [tabs = m_tabs, tab, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] { tabs->Activate(tab); });
    };
    button.Click(activate);
    closeButton.Click([tabs = m_tabs, tab, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] { tabs->Close(tab); });
    });
    skerry::OnMiddleClick(element, m_errors, [tabs = m_tabs, tab](auto&&) { tabs->Close(tab); });
    return {
        tab, element, button, content.GetAt(0), label.GetAt(0).as<Image>(), label.GetAt(1).as<TextBlock>()};
}

std::optional<skerry::DropOffer> TabStripView::OfferDrop(DragEventArgs const& args,
                                                         const skerry::DraggedFiles& files) const
{
    for (const Header& header : m_headers)
    {
        const auto position = args.GetPosition(header.element);
        if (position.X >= 0 && position.X < header.element.ActualWidth())
        {
            const skerry::FolderPath& folder = header.tab->folder->Folder();
            return skerry::OfferFolder(args, files, folder.Text(), folder.Name(), header.element,
                                       m_tabs->Active()->files);
        }
    }
    return std::nullopt;
}

} // namespace winrt::Skerry::implementation
