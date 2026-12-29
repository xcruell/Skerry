#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Controls/SectionStack.h"
#include "Themes/IconProvider.h"

namespace skerry
{

// Lets the user release a section of the sidebar with a right click on its heading, drag its edge, and fix it
// again. One section, the filler, takes what the others leave, so its edge changes the one beside it.
class SectionResizing : public std::enable_shared_from_this<SectionResizing>
{
public:
    using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;

    struct Section
    {
        // Fills the height of the section. The frame is added to it.
        winrt::Microsoft::UI::Xaml::Controls::Grid root{nullptr};
        FrameworkElement heading{nullptr};
        // Covers a part of the heading.
        FrameworkElement name{nullptr};
        // Only visible while the section is open.
        FrameworkElement content{nullptr};
        // Null for the filler, of which there is exactly one.
        std::optional<double> Settings::* height{};
    };

    SectionResizing(winrt::com_ptr<winrt::Skerry::implementation::SectionStack> stack,
                    std::vector<Section> sections, UserSettings& settings, IconProvider& icons,
                    slipway::ErrorReporter& errors);

    // Call it once, directly after the constructor.
    void Connect();
    // Call it after sections were hidden, shown or moved.
    void Update();

private:
    struct Frame
    {
        FrameworkElement element{nullptr};
        winrt::Microsoft::UI::Xaml::Controls::Primitives::Thumb grip{nullptr};
    };

    [[nodiscard]] const Section& Filler() const;
    [[nodiscard]] bool IsFillerVisible() const;
    [[nodiscard]] uint32_t PlaceOf(const Section& section) const;
    // Between such a section and the filler, its upper edge moves. All others grow downwards.
    [[nodiscard]] bool IsBelowFiller(size_t index) const;
    [[nodiscard]] bool IsOpen(size_t index) const;
    [[nodiscard]] bool IsFree(size_t index) const;
    // The section whose height changes with the edge of this one. Empty if there is none.
    [[nodiscard]] std::optional<size_t> TargetOf(size_t index) const;
    void Release(size_t index, bool isFree);
    void ShowMenu(size_t index, std::optional<winrt::Windows::Foundation::Point> position);
    [[nodiscard]] Frame CreateFrame(size_t index);
    // distance is positive downwards.
    void Drag(size_t index, double startHeight, double distance);
    void Reset(size_t index);

    // The view owns this object and the elements.
    winrt::com_ptr<winrt::Skerry::implementation::SectionStack> m_stack;
    std::vector<Section> m_sections;
    std::vector<Frame> m_frames;
    UserSettings& m_settings;
    IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
};

} // namespace skerry
