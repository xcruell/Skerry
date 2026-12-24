#include "pch.h"
#include "Controls/SectionResizing.h"

#include "Controls/CommandMenu.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Microsoft::UI::Input::InputSystemCursor;
using winrt::Microsoft::UI::Input::InputSystemCursorShape;
using winrt::Windows::System::VirtualKey;

namespace
{

constexpr const wchar_t* ErrorContext = L"Section height";

} // namespace

SectionResizing::SectionResizing(winrt::com_ptr<winrt::Skerry::implementation::SectionStack> stack,
                                 std::vector<Section> sections, UserSettings& settings, IconProvider& icons,
                                 ErrorReporter& errors)
    : m_stack{std::move(stack)}, m_sections{std::move(sections)}, m_settings{settings}, m_icons{icons},
      m_errors{errors}
{
}

void SectionResizing::Connect()
{
    m_stack->HeightsFrom([weakSelf = weak_from_this()](uint32_t index) -> std::optional<double> {
        const auto self = weakSelf.lock();
        const auto height = self ? self->m_sections.at(index).height : nullptr;
        return height && self->IsOpen(index) ? self->m_settings.Current().*height : std::nullopt;
    });
    for (size_t index = 0; index < m_sections.size(); ++index)
    {
        m_frames.push_back(CreateFrame(index));
        m_sections[index].root.Children().Append(m_frames[index].element);
        m_sections[index].heading.ContextRequested(
            [weakSelf = weak_from_this(), index,
             &errors = m_errors](UIElement const& sender, Input::ContextRequestedEventArgs const& args) {
                errors.Guard(ErrorContext, [&] {
                    if (const auto self = weakSelf.lock())
                    {
                        args.Handled(true);
                        winrt::Windows::Foundation::Point position;
                        // No position if a key was used.
                        const bool hasPosition = args.TryGetPosition(sender, position);
                        self->ShowMenu(index, hasPosition ? std::optional{position} : std::nullopt);
                    }
                });
            });
        m_sections[index].content.RegisterPropertyChangedCallback(
            UIElement::VisibilityProperty(),
            [weakSelf = weak_from_this(), &errors = m_errors](auto&&, auto&&) {
                errors.Guard(ErrorContext, [&] {
                    if (const auto self = weakSelf.lock())
                    {
                        self->Update();
                    }
                });
            });
    }
}

void SectionResizing::Update()
{
    for (size_t index = 0; index < m_sections.size(); ++index)
    {
        // A closed section has no height that could be changed.
        if (!TargetOf(index))
        {
            Release(index, false);
        }
        // Without the first section, the others start at the top, and only their lower edge can move.
        const bool isAtTop = index > 0 && m_sections.front().root.Visibility() == Visibility::Visible;
        m_frames[index].grip.VerticalAlignment(isAtTop ? VerticalAlignment::Top : VerticalAlignment::Bottom);
    }
    m_stack->InvalidateMeasure();
}

bool SectionResizing::IsOpen(size_t index) const
{
    const Section& section = m_sections[index];
    return section.root.Visibility() == Visibility::Visible &&
           section.content.Visibility() == Visibility::Visible;
}

bool SectionResizing::IsFree(size_t index) const
{
    return m_frames[index].element.Visibility() == Visibility::Visible;
}

std::optional<size_t> SectionResizing::TargetOf(size_t index) const
{
    if (!IsOpen(index))
    {
        return std::nullopt;
    }
    if (index > 0)
    {
        return index;
    }
    for (size_t next = 1; next < m_sections.size(); ++next)
    {
        if (IsOpen(next))
        {
            return next;
        }
    }
    return std::nullopt;
}

void SectionResizing::Release(size_t index, bool isFree)
{
    m_frames[index].element.Visibility(isFree ? Visibility::Visible : Visibility::Collapsed);
}

void SectionResizing::ShowMenu(size_t index, std::optional<winrt::Windows::Foundation::Point> position)
{
    const Texts& texts = CurrentTexts();
    const auto action = [&](const wchar_t* name, Icon icon, bool isAvailable,
                            std::function<void(SectionResizing&)> run) {
        return Command{.id = std::nullopt,
                       .name = name,
                       .shortcut = std::nullopt,
                       .canExecute = [isAvailable] { return isAvailable; },
                       .execute =
                           [weakSelf = weak_from_this(), run = std::move(run)] {
                               if (const auto self = weakSelf.lock())
                               {
                                   run(*self);
                               }
                           },
                       .isChecked = [] { return false; },
                       .icon = icon};
    };
    const bool isFree = IsFree(index);
    const auto target = TargetOf(index);
    CommandMenu menu{m_icons, m_errors};
    menu.Add(action(isFree ? texts.lockHeight() : texts.unlockHeight(), isFree ? Icon::Lock : Icon::Edit,
                    target.has_value(), [index, isFree](SectionResizing& self) {
                        self.Release(index, !isFree);
                        if (!isFree)
                        {
                            self.m_frames[index].grip.Focus(FocusState::Programmatic);
                        }
                    }));
    const bool isChanged = target && (m_settings.Current().*m_sections[*target].height).has_value();
    menu.Add(action(texts.usualHeight(), Icon::Undo, isChanged,
                    [index](SectionResizing& self) { self.Reset(index); }));
    menu.Show(m_sections[index].heading, position);
}

SectionResizing::Frame SectionResizing::CreateFrame(size_t index)
{
    const Texts& texts = CurrentTexts();
    Border border;
    border.Style(ThemeResource<Style>(L"SectionFrameStyle"));
    border.IsHitTestVisible(false);
    Primitives::Thumb grip;
    grip.Style(ThemeResource<Style>(L"SectionGripStyle"));
    Automation::AutomationProperties::SetName(grip, texts.dragHeight());
    ToolTipService::SetToolTip(grip, winrt::box_value(winrt::hstring{texts.dragHeight()}));
    // See SplitPanes.
    grip.as<IUIElementProtected>().ProtectedCursor(
        InputSystemCursor::Create(InputSystemCursorShape::SizeNorthSouth));
    Grid element;
    element.Children().Append(border);
    element.Children().Append(grip);
    // Covers the heading and the content.
    Grid::SetRowSpan(element, 2);
    element.Visibility(Visibility::Collapsed);

    struct Movement
    {
        double startHeight{};
        double distance{};
    };
    const auto movement = std::make_shared<Movement>();
    const auto guarded = [weakSelf = weak_from_this(), &errors = m_errors](auto action) {
        errors.Guard(ErrorContext, [&] {
            if (const auto self = weakSelf.lock())
            {
                action(*self);
            }
        });
    };
    const auto start = [index, movement](SectionResizing& self) {
        const auto target = self.TargetOf(index);
        *movement = {target ? self.m_sections[*target].root.ActualHeight() : 0, 0};
    };
    grip.DragStarted([guarded, start](auto&&, auto&&) { guarded(start); });
    grip.DragDelta([index, guarded, movement](auto&&, Primitives::DragDeltaEventArgs const& args) {
        movement->distance += args.VerticalChange();
        guarded([&](SectionResizing& self) { self.Drag(index, movement->startHeight, movement->distance); });
    });
    grip.DoubleTapped(
        [index, guarded](auto&&, auto&&) { guarded([&](SectionResizing& self) { self.Reset(index); }); });
    grip.KeyDown([index, guarded, start, movement](auto&&, Input::KeyRoutedEventArgs const& args) {
        const bool isUp = args.Key() == VirtualKey::Up;
        if (isUp || args.Key() == VirtualKey::Down)
        {
            args.Handled(true);
            guarded([&](SectionResizing& self) {
                start(self);
                const double step = ThemeResource<double>(L"SectionKeyStep");
                self.Drag(index, movement->startHeight, isUp ? -step : step);
            });
        }
        else if (args.Key() == VirtualKey::Escape || args.Key() == VirtualKey::Enter)
        {
            args.Handled(true);
            guarded([&](SectionResizing& self) {
                self.Release(index, false);
                self.m_sections[index].heading.Focus(FocusState::Programmatic);
            });
        }
    });
    return {element, grip};
}

void SectionResizing::Drag(size_t index, double startHeight, double distance)
{
    const auto target = TargetOf(index);
    if (!target)
    {
        return;
    }
    const bool hasFirst = m_sections.front().root.Visibility() == Visibility::Visible;
    double others = 0;
    for (size_t other = 1; other < m_sections.size(); ++other)
    {
        others += other == *target ? 0 : m_sections[other].root.ActualHeight();
    }
    const double smallest = ThemeResource<double>(L"SidebarSectionMinHeight");
    const double largest = std::max(smallest, m_stack->ActualHeight() - others - (hasFirst ? smallest : 0));
    // Below the first section, the upper edge moves.
    const double height = std::clamp(startHeight + (hasFirst ? -distance : distance), smallest, largest);
    m_settings.Change([&](Settings& settings) { settings.*m_sections[*target].height = height; });
    m_stack->InvalidateMeasure();
}

void SectionResizing::Reset(size_t index)
{
    if (const auto target = TargetOf(index))
    {
        m_settings.Change([&](Settings& settings) { (settings.*m_sections[*target].height).reset(); });
        m_stack->InvalidateMeasure();
    }
}

} // namespace skerry
