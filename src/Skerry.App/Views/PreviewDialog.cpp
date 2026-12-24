#include "pch.h"
#include "Views/PreviewDialog.h"

#include "Controls/StyledElements.h"
#include "Domain/FileItemFormatter.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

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
    Preview(FrameworkElement const& owner, FilePreview& previews) : m_previews{previews}
    {
        const auto window = owner.XamlRoot().Size();
        const double share = ThemeResource<double>(L"PreviewShare");
        m_space = {std::floor(window.Width * share), std::floor(window.Height * share),
                   owner.XamlRoot().RasterizationScale()};
        m_text = CreateText({}, L"PreviewTextStyle");
        m_message = CreateText({}, L"LookTextStyle");
        m_message.VerticalAlignment(VerticalAlignment::Center);
        m_scroller.Content(m_text);
        Grid stage;
        stage.Width(m_space.width);
        stage.Height(m_space.height);
        stage.Children().Append(m_scroller);
        stage.Children().Append(m_image);
        stage.Children().Append(m_message);
        m_details = CreateText({}, L"LookTextStyle");
        StackPanel content;
        content.Spacing(ThemeResource<double>(L"LookSpacing"));
        content.Children().Append(stage);
        content.Children().Append(m_details);
        m_dialog = BuildDialog(owner, L"", content);
        m_dialog.CloseButtonText(CurrentTexts().close());
        // Otherwise WinUI limits the size to that of a question.
        const auto unlimited = winrt::box_value(std::numeric_limits<double>::infinity());
        m_dialog.Resources().Insert(winrt::box_value(L"ContentDialogMaxWidth"), unlimited);
        m_dialog.Resources().Insert(winrt::box_value(L"ContentDialogMaxHeight"), unlimited);
    }

    ~Preview()
    {
        m_loading.request_stop();
    }

    void Show(const PreviewedFile& file)
    {
        m_loading.request_stop();
        m_loading = {};
        m_dialog.Title(winrt::box_value(winrt::hstring{file.item.name}));
        m_details.Text(DescribeItem(file.item, std::nullopt));
        Fill({.problem = CurrentTexts().loading()});
        m_previews.Load(file.path, file.item, m_space, m_loading.get_token(),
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

    void Scroll(int direction) const
    {
        if (m_scroller.Visibility() == Visibility::Visible && m_scroller.ScrollableHeight() > 0)
        {
            const double target = m_scroller.VerticalOffset() + direction * m_scroller.ViewportHeight() / 2;
            m_scroller.ScrollTo(0, std::clamp(target, 0.0, m_scroller.ScrollableHeight()));
        }
    }

private:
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
    FilePreview::Space m_space;
    ContentDialog m_dialog{nullptr};
    Image m_image;
    ScrollView m_scroller;
    TextBlock m_text{nullptr};
    TextBlock m_message{nullptr};
    TextBlock m_details{nullptr};
    std::stop_source m_loading;
};

} // namespace

void ShowPreview(FrameworkElement const& owner, PreviewedFile file,
                 std::function<std::optional<PreviewedFile>(int)> step, std::function<void()> closed,
                 FilePreview& previews, DialogQueue& dialogs, ErrorReporter& errors)
{
    const auto preview = std::make_shared<Preview>(owner, previews);
    preview->Show(file);
    preview->Dialog().PreviewKeyDown([weakPreview = std::weak_ptr{preview}, step = std::move(step),
                                      &errors](auto&&, Input::KeyRoutedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            const auto open = weakPreview.lock();
            if (!open)
            {
                return;
            }
            const VirtualKey key = args.Key();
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
    dialogs.Show(preview->Dialog(), [preview, closed = std::move(closed)](auto&&) { closed(); });
}

} // namespace skerry
