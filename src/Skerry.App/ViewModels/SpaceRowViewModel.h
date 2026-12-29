#pragma once

#include "SpaceRowViewModel.g.h"

namespace winrt::Skerry::implementation
{

struct SpaceRowViewModel : SpaceRowViewModelT<SpaceRowViewModel>
{
    struct Values
    {
        // Empty for the line that stands for all small files.
        std::wstring path;
        bool isFolder{};
        // Of the folder in the tree.
        size_t folder{};
        Microsoft::UI::Xaml::Media::ImageSource icon{nullptr};
        std::wstring name;
        std::wstring detail;
        std::wstring size;
        double share{};
        Microsoft::UI::Xaml::Thickness indent{};
        bool canOpen{};
        bool isOpen{};
    };

    explicit SpaceRowViewModel(Values values);

    [[nodiscard]] const Values& Shown() const noexcept;
    // Lines keep their place while the numbers change, and may stand for something else afterwards.
    void Update(Values values);

    Microsoft::UI::Xaml::Media::ImageSource Icon() const;
    hstring Name() const;
    hstring Detail() const;
    hstring Size() const;
    double Share() const noexcept;
    Microsoft::UI::Xaml::Thickness Indent() const noexcept;
    bool IsClosed() const noexcept;
    bool IsOpen() const noexcept;

    event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
    void PropertyChanged(event_token const& token) noexcept;

private:
    Values m_values;
    event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};

} // namespace winrt::Skerry::implementation
