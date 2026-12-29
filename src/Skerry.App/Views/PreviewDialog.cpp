#include "pch.h"
#include "Views/PreviewDialog.h"

#include "Controls/MediaPlayback.h"
#include "Slipway/Controls/StyledElements.h"
#include "Domain/FileItemFormatter.h"
#include "Domain/FileTypes.h"
#include "Slipway.Core/Language/Language.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::System::VirtualKey;

namespace
{

constexpr const wchar_t* ErrorContext = L"Preview";

// Lives as long as the dialog.
class Preview : public std::enable_shared_from_this<Preview>
{
public:
    Preview(FrameworkElement const& owner, const PreviewServices& services)
        : m_previews{services.previews},
          m_media{std::make_shared<MediaPlayback>(services.settings, services.icons, services.errors)}
    {
        const auto window = owner.XamlRoot().Size();
        const double share = slipway::ThemeResource<double>(L"PreviewShare");
        m_space = {std::floor(window.Width * share), std::floor(window.Height * share),
                   owner.XamlRoot().RasterizationScale()};
        m_text = slipway::CreateText({}, L"PreviewTextStyle");
        m_message = slipway::CreateText({}, L"FormTextStyle");
        m_message.VerticalAlignment(VerticalAlignment::Center);
        m_scroller.Content(m_text);
        Grid stage;
        stage.Width(m_space.width);
        stage.Height(m_space.height);
        stage.Children().Append(m_scroller);
        stage.Children().Append(m_image);
        stage.Children().Append(m_message);
        for (const auto& height :
             {GridLengthHelper::FromValueAndType(1, GridUnitType::Star), GridLengthHelper::Auto()})
        {
            RowDefinition row;
            row.Height(height);
            stage.RowDefinitions().Append(row);
        }
        Grid::SetRow(m_media->Bar(), 1);
        stage.Children().Append(m_media->Picture());
        stage.Children().Append(m_media->Bar());
        m_details = slipway::CreateText({}, L"FormTextStyle");
        StackPanel content;
        content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
        content.Children().Append(stage);
        content.Children().Append(m_details);
        m_dialog = slipway::BuildDialog(owner, L"", content);
        m_dialog.CloseButtonText(slipway::CurrentTexts().close());
        // Otherwise WinUI limits the size to that of a question.
        const auto unlimited = winrt::box_value(std::numeric_limits<double>::infinity());
        m_dialog.Resources().Insert(winrt::box_value(L"ContentDialogMaxWidth"), unlimited);
        m_dialog.Resources().Insert(winrt::box_value(L"ContentDialogMaxHeight"), unlimited);
    }

    ~Preview()
    {
        m_loading.request_stop();
    }

    // Call it once, directly after the constructor.
    void Connect()
    {
        m_media->Connect({.opened =
                              [weakSelf = weak_from_this()](std::optional<slipway::PixelSize> size) {
                                  if (const auto self = weakSelf.lock())
                                  {
                                      self->ShowOpened(size);
                                  }
                              },
                          .failed =
                              [weakSelf = weak_from_this()] {
                                  if (const auto self = weakSelf.lock())
                                  {
                                      self->m_loading.request_stop();
                                      self->ShowMedia(false, false);
                                      self->Fill({.problem = CurrentTexts().cannotPlay()});
                                  }
                              }});
    }

    void Show(const PreviewedFile& file)
    {
        Stop();
        m_loading = {};
        m_item = file.item;
        const PreviewKind kind = PreviewKindOf(file.item);
        // Playing a cloud file would download it.
        const bool isVideo = file.item.isContentLocal && kind == PreviewKind::Video;
        const bool isSound = file.item.isContentLocal && kind == PreviewKind::Audio;
        ShowMedia(isVideo, isVideo || isSound);
        m_dialog.Title(winrt::box_value(winrt::hstring{file.item.name}));
        m_details.Text(DescribeItem(file.item, std::nullopt));
        Fill({.problem = slipway::CurrentTexts().loading()});
        if (isVideo || isSound)
        {
            m_media->Open(file.path);
        }
        if (isVideo)
        {
            return;
        }
        FilePreview::Space space = m_space;
        space.height -= isSound ? slipway::ThemeResource<double>(L"MediaBarHeight") : 0;
        m_previews.Load(file.path, file.item, space, m_loading.get_token(),
                        [weakSelf = weak_from_this(), item = file.item](FilePreview::Content content) {
                            if (const auto self = weakSelf.lock())
                            {
                                self->m_details.Text(DescribeItem(item, content.imageSize));
                                self->Fill(content);
                            }
                        });
    }

    [[nodiscard]] const ContentDialog& Dialog() const noexcept
    {
        return m_dialog;
    }

    // Without the Tab key, the user has not chosen a control: the dialog gives the first one the focus
    // itself.
    [[nodiscard]] bool LeavesKeyToControls(VirtualKey key)
    {
        m_usesTab = m_usesTab || key == VirtualKey::Tab;
        return m_usesTab && m_media->HasKeyboard();
    }

    // Ends loading and playing, and releases the file.
    void Stop()
    {
        m_loading.request_stop();
        m_media->Close();
    }

    // The volume, or the place in the text.
    void Scroll(int direction) const
    {
        if (m_media->IsOpen())
        {
            m_media->ChangeVolume(-direction);
            return;
        }
        if (m_scroller.Visibility() == Visibility::Visible && m_scroller.ScrollableHeight() > 0)
        {
            const double target = m_scroller.VerticalOffset() + direction * m_scroller.ViewportHeight() / 2;
            m_scroller.ScrollTo(0, std::clamp(target, 0.0, m_scroller.ScrollableHeight()));
        }
    }

private:
    void ShowMedia(bool showsPicture, bool showsBar) const
    {
        m_media->Picture().Visibility(showsPicture ? Visibility::Visible : Visibility::Collapsed);
        m_media->Bar().Visibility(showsBar ? Visibility::Visible : Visibility::Collapsed);
    }

    void ShowOpened(std::optional<slipway::PixelSize> size) const
    {
        m_details.Text(DescribeItem(m_item, size));
        // A sound keeps its picture, which may be there already.
        if (m_media->Picture().Visibility() == Visibility::Visible)
        {
            Fill({});
        }
    }

    void Fill(const FilePreview::Content& content) const
    {
        const auto show = [](UIElement const& element, bool isVisible) {
            element.Visibility(isVisible ? Visibility::Visible : Visibility::Collapsed);
        };
        m_image.Source(content.image);
        m_image.Width(content.width);
        m_image.Height(content.height);
        m_text.Text(content.text);
        m_message.Text(content.problem);
        show(m_image, content.image != nullptr);
        show(m_scroller, !content.text.empty());
        show(m_message, !content.problem.empty());
    }

    FilePreview& m_previews;
    std::shared_ptr<MediaPlayback> m_media;
    slipway::FileItem m_item;
    FilePreview::Space m_space;
    ContentDialog m_dialog{nullptr};
    Image m_image;
    ScrollView m_scroller;
    TextBlock m_text{nullptr};
    TextBlock m_message{nullptr};
    TextBlock m_details{nullptr};
    std::stop_source m_loading;
    bool m_usesTab{};
};

} // namespace

void ShowPreview(FrameworkElement const& owner, PreviewedFile file,
                 std::function<std::optional<PreviewedFile>(int)> step, std::function<void()> closed,
                 PreviewServices services)
{
    const auto preview = std::make_shared<Preview>(owner, services);
    preview->Connect();
    preview->Show(file);
    preview->Dialog().PreviewKeyDown(
        [weakPreview = std::weak_ptr{preview}, step = std::move(step),
         &errors = services.errors](auto&&, Input::KeyRoutedEventArgs const& args) {
            errors.Guard(ErrorContext, [&] {
                const auto open = weakPreview.lock();
                const VirtualKey key = args.Key();
                if (!open || open->LeavesKeyToControls(key))
                {
                    return;
                }
                if (key == VirtualKey::Space)
                {
                    args.Handled(true);
                    // The key that has opened the preview may still be down.
                    if (!args.KeyStatus().WasKeyDown)
                    {
                        open->Dialog().Hide();
                    }
                }
                else if (key == VirtualKey::Left || key == VirtualKey::Right)
                {
                    args.Handled(true);
                    if (const auto next = step(key == VirtualKey::Left ? -1 : 1))
                    {
                        open->Show(*next);
                    }
                }
                else if (key == VirtualKey::Up || key == VirtualKey::Down)
                {
                    args.Handled(true);
                    open->Scroll(key == VirtualKey::Up ? -1 : 1);
                }
            });
        });
    // Keeps the preview until the dialog is closed.
    services.dialogs.Show(preview->Dialog(), [preview, closed = std::move(closed)](auto&&) {
        preview->Stop();
        closed();
    });
}

} // namespace skerry
