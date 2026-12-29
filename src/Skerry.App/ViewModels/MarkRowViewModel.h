#pragma once

#include "MarkRowViewModel.g.h"

namespace winrt::Skerry::implementation
{

struct MarkRowViewModel : MarkRowViewModelT<MarkRowViewModel>
{
    struct Values
    {
        bool isHeading{};
        Microsoft::UI::Xaml::Media::ImageSource icon{nullptr};
        std::wstring name;
        std::wstring detail;
        std::wstring firstValue;
        std::wstring secondValue;
        bool isMarked{};
    };

    explicit MarkRowViewModel(Values values);

    [[nodiscard]] bool IsMarkedNow() const noexcept;
    // Also tells the view if nothing has changed, because a click changes the mark by itself.
    void Mark(bool isMarked);

    bool IsHeading() const noexcept;
    bool IsEntry() const noexcept;
    Microsoft::UI::Xaml::Media::ImageSource Icon() const;
    Windows::Foundation::IReference<bool> IsMarked() const;
    hstring Name() const;
    hstring Detail() const;
    bool HasDetail() const noexcept;
    hstring FirstValue() const;
    hstring SecondValue() const;

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    Values m_values;
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
