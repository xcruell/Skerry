#include "pch.h"
#include "ViewModels/FolderViewModel.h"

#include "ViewModels/FileItemViewModel.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;
using winrt::Windows::Foundation::IInspectable;
using ItemImplementation = winrt::Skerry::implementation::FileItemViewModel;

namespace
{

std::wstring DescribeCount(size_t visible, size_t hidden)
{
    std::wstring text = visible == 1 ? L"1 Element" : std::format(L"{} Elemente", visible);
    if (hidden > 0)
    {
        text += std::format(L" · {} ausgeblendet", hidden);
    }
    return text;
}

} // namespace

FolderViewModel::FolderViewModel(FolderPath start, const DirectoryReader& reader,
                                 ThumbnailService& thumbnails, FileLauncher& launcher, ErrorReporter& errors)
    : m_reader{reader}, m_thumbnails{thumbnails}, m_launcher{launcher}, m_errors{errors},
      m_dispatcher{DispatcherQueue::GetForCurrentThread()}, m_history{std::move(start)},
      m_items{winrt::single_threaded_vector<IInspectable>()}
{
}

FolderViewModel::~FolderViewModel()
{
    m_loading.request_stop();
}

const FolderPath& FolderViewModel::Folder() const noexcept
{
    return m_history.Current();
}

FolderState FolderViewModel::State() const noexcept
{
    return m_state;
}

FolderViewModel::ItemList FolderViewModel::Items() const
{
    return m_items;
}

const std::wstring& FolderViewModel::Status() const noexcept
{
    return m_status;
}

const std::wstring& FolderViewModel::Notice() const noexcept
{
    return m_notice;
}

bool FolderViewModel::CanGoBack() const noexcept
{
    return m_history.CanGoBack();
}

bool FolderViewModel::CanGoForward() const noexcept
{
    return m_history.CanGoForward();
}

bool FolderViewModel::CanGoUp() const
{
    return Folder().Parent().has_value();
}

void FolderViewModel::GoBack()
{
    m_history.GoBack();
    Load();
}

void FolderViewModel::GoForward()
{
    m_history.GoForward();
    Load();
}

void FolderViewModel::GoUp()
{
    Visit(Folder().Parent().value());
}

void FolderViewModel::GoTo(std::wstring_view address)
{
    auto folder = FolderPath::Parse(address);
    if (!folder.HasValue())
    {
        ShowNotice(folder.Error().Message());
        return;
    }
    Visit(std::move(folder).Value());
}

void FolderViewModel::Refresh()
{
    Load();
}

void FolderViewModel::Open(winrt::Skerry::FileItemViewModel const& item)
{
    const FileItem& file = winrt::get_self<ItemImplementation>(item)->Item();
    if (file.isFolder)
    {
        Visit(Folder().Child(file.name));
        return;
    }
    m_launcher.Open(Folder().PathOf(file.name), [weakSelf = get_weak(), dispatcher = m_dispatcher,
                                                 name = file.name](const FileError& error) {
        // False only if the window has been closed in the meantime.
        static_cast<void>(dispatcher.TryEnqueue(
            [weakSelf, notice = std::format(L"„{}“ lässt sich nicht öffnen. {}", name, error.Message())] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(L"Datei öffnen", [&] { self->ShowNotice(notice); });
                }
            }));
    });
}

SortOrder FolderViewModel::Order() const noexcept
{
    return m_order;
}

void FolderViewModel::Order(SortOrder order)
{
    if (order != m_order)
    {
        m_order = order;
        Load();
    }
}

void FolderViewModel::Visit(FolderPath folder)
{
    m_history.Visit(std::move(folder));
    Load();
}

void FolderViewModel::Load()
{
    m_loading.request_stop();
    m_loading = {};
    m_state = FolderState::Loading;
    // The old entries must not stay clickable, because they belong to another folder.
    m_items = winrt::single_threaded_vector<IInspectable>();
    m_status.clear();
    m_notice.clear();
    LoadInBackground(get_weak(), m_dispatcher, m_reader, Folder(), m_order, m_loading.get_token());
    m_changed();
}

winrt::fire_and_forget FolderViewModel::LoadInBackground(winrt::weak_ref<FolderViewModel> weakSelf,
                                                         DispatcherQueue dispatcher, DirectoryReader reader,
                                                         FolderPath folder, SortOrder order,
                                                         std::stop_token stop)
{
    co_await winrt::resume_background();

    auto outcome = std::make_shared<Outcome>();
    try
    {
        outcome->content = ReadContent(reader, folder, order, stop);
    }
    catch (...)
    {
        // Reported on the UI thread, by the guard below.
        outcome->unexpectedError = std::current_exception();
    }
    // False only if the window has been closed in the meantime.
    static_cast<void>(dispatcher.TryEnqueue([weakSelf, outcome, stop] {
        const auto self = weakSelf.get();
        if (self && !stop.stop_requested())
        {
            self->m_errors.Guard(L"Ordner lesen", [&] { self->Finish(std::move(*outcome)); });
        }
    }));
}

std::optional<Result<FolderViewModel::Content>> FolderViewModel::ReadContent(const DirectoryReader& reader,
                                                                             const FolderPath& folder,
                                                                             SortOrder order,
                                                                             std::stop_token stop)
{
    auto result = reader.Read(folder, stop);
    if (!result)
    {
        return std::nullopt;
    }
    if (!result->HasValue())
    {
        return result->Error();
    }
    auto files = std::move(*result).Value();
    Content content;
    content.hiddenCount = std::erase_if(files, [](const FileItem& file) { return file.isHidden; });
    Sort(files, order);
    content.items.reserve(files.size());
    for (auto& file : files)
    {
        content.items.push_back(winrt::make<ItemImplementation>(std::move(file)));
    }
    return content;
}

void FolderViewModel::Finish(Outcome outcome)
{
    if (outcome.unexpectedError)
    {
        m_state = FolderState::Failed;
        m_status = L"Der Ordner konnte wegen eines unerwarteten Fehlers nicht gelesen werden.";
        m_changed();
        std::rethrow_exception(outcome.unexpectedError);
    }
    // Empty only after a stop request, and those never get here.
    auto& result = outcome.content.value();
    if (result.HasValue())
    {
        Content content = std::move(result).Value();
        m_state = FolderState::Ready;
        m_status = DescribeCount(content.items.size(), content.hiddenCount);
        m_items = winrt::single_threaded_vector(std::move(content.items));
    }
    else
    {
        m_state = FolderState::Failed;
        m_status = result.Error().Message();
    }
    m_changed();
}

void FolderViewModel::ShowNotice(std::wstring notice)
{
    m_notice = std::move(notice);
    m_changed();
}

void FolderViewModel::PreviewScale(double previewSize, double scale)
{
    const int pixels = static_cast<int>(std::lround(previewSize * scale));
    if (pixels == m_thumbnailPixels && scale == m_scale)
    {
        return;
    }
    m_thumbnailPixels = pixels;
    m_scale = scale;
    for (const auto& item : m_visibleItems)
    {
        RequestThumbnail(item);
    }
}

void FolderViewModel::ShowThumbnail(winrt::Skerry::FileItemViewModel const& item)
{
    m_visibleItems.push_back(item);
    RequestThumbnail(item);
}

void FolderViewModel::HideThumbnail(winrt::Skerry::FileItemViewModel const& item)
{
    std::erase(m_visibleItems, item);
    winrt::get_self<ItemImplementation>(item)->ClearThumbnail();
}

void FolderViewModel::RequestThumbnail(winrt::Skerry::FileItemViewModel const& item)
{
    const auto implementation = winrt::get_self<ItemImplementation>(item);
    const FileItem& file = implementation->Item();
    const std::stop_token stop = implementation->BeginThumbnail();
    m_thumbnails.Request(
        {Folder().PathOf(file.name), file.modified, file.isContentLocal, m_thumbnailPixels}, stop,
        [weakSelf = get_weak(), weakItem = winrt::make_weak(item), dispatcher = m_dispatcher, stop,
         scale = m_scale](Result<std::shared_ptr<const Thumbnail>> result) {
            // False only if the window has been closed in the meantime.
            static_cast<void>(
                dispatcher.TryEnqueue([weakSelf, weakItem, stop, scale, result = std::move(result)] {
                    const auto self = weakSelf.get();
                    const auto target = weakItem.get();
                    if (!self || !target || stop.stop_requested())
                    {
                        return;
                    }
                    self->m_errors.Guard(L"Vorschaubild", [&] {
                        const auto targetImplementation = winrt::get_self<ItemImplementation>(target);
                        if (result.HasValue())
                        {
                            targetImplementation->ShowThumbnail(*result.Value(), scale);
                        }
                        else
                        {
                            targetImplementation->ShowThumbnailFailure();
                        }
                    });
                }));
        });
}

winrt::event_token FolderViewModel::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void FolderViewModel::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
