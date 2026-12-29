#include "pch.h"
#include "ViewModels/DriveViewModel.h"
#if __has_include("DriveViewModel.g.cpp")
#include "DriveViewModel.g.cpp"
#endif

#include "Domain/FileItemFormatter.h"
#include "Language/Texts.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

DriveViewModel::DriveViewModel(slipway::Drive drive, Media::ImageSource icon)
    : m_drive{std::move(drive)}, m_icon{std::move(icon)}
{
}

const slipway::Drive& DriveViewModel::Drive() const noexcept
{
    return m_drive;
}

void DriveViewModel::ShowSpace(const slipway::Result<slipway::DriveSpace>& space)
{
    if (space.HasValue())
    {
        const auto& value = space.Value();
        m_label = value.label;
        m_status = skerry::CurrentTexts().spaceFree(slipway::FormatSize(value.free),
                                                    slipway::FormatSize(value.total));
        m_usedPercent =
            value.total == 0 ? 0.0 : 100.0 * static_cast<double>(value.total - value.free) / value.total;
    }
    else
    {
        m_status = space.Error().kind == slipway::FileErrorKind::Unavailable
                       ? skerry::CurrentTexts().unavailable()
                       : space.Error().Message();
        m_usedPercent.reset();
    }
    for (const wchar_t* property : {L"Name", L"Status", L"HasSpace", L"UsedPercent", L"IsAlmostFull"})
    {
        m_propertyChanged(*this, Data::PropertyChangedEventArgs{property});
    }
}

std::wstring DriveViewModel::Label() const
{
    if (!m_label.empty())
    {
        return m_label;
    }
    return m_drive.kind == slipway::DriveKind::Network ? skerry::CurrentTexts().networkDrive()
                                                       : skerry::CurrentTexts().localDrive();
}

hstring DriveViewModel::Name() const
{
    return hstring{m_drive.name.empty() ? std::format(L"{} ({})", Label(), m_drive.root.substr(0, 2))
                                        : m_drive.name};
}

std::wstring DriveViewModel::ShortName() const
{
    return m_drive.name.empty() ? std::format(L"{} {}", m_drive.root.substr(0, 2), Label()) : m_drive.name;
}

hstring DriveViewModel::Path() const
{
    return hstring{m_drive.root};
}

hstring DriveViewModel::Status() const
{
    return hstring{m_status};
}

Media::ImageSource DriveViewModel::Icon() const
{
    return m_icon;
}

bool DriveViewModel::HasSpace() const noexcept
{
    return m_usedPercent.has_value();
}

double DriveViewModel::UsedPercent() const noexcept
{
    return m_usedPercent.value_or(0.0);
}

bool DriveViewModel::IsAlmostFull() const noexcept
{
    constexpr double AlmostFullPercent = 90.0;
    return UsedPercent() >= AlmostFullPercent;
}

event_token DriveViewModel::PropertyChanged(Data::PropertyChangedEventHandler const& handler)
{
    return m_propertyChanged.add(handler);
}

void DriveViewModel::PropertyChanged(event_token const& token) noexcept
{
    m_propertyChanged.remove(token);
}

} // namespace winrt::Skerry::implementation
