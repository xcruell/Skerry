#include "ThumbnailService.h"

#include <algorithm>
#include <filesystem>
#include <utility>

#include <objbase.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Domain/FileTypes.h"
#include "Shell/Shortcut.h"
#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway.Core/Platform/LocalContent.h"

namespace skerry
{

namespace
{

constexpr int QuickThreadCount = 3;
constexpr int SlowThreadCount = 4;
constexpr size_t MaximumTypeIcons = 100;
// Enough for about 1700 previews of 120 x 120 pixels, or 240 of the largest at 125 %.
constexpr size_t CacheCapacity = 96 * 1024 * 1024;

} // namespace

ThumbnailService::ThumbnailService(slipway::UnexpectedErrorHandler onUnexpectedError)
    : m_onUnexpectedError{std::move(onUnexpectedError)}
{
    const auto start = [this](int count, Lane& lane, Work serve) {
        for (int i = 0; i < count; ++i)
        {
            m_threads.emplace_back(
                [this, &lane, serve](std::stop_token stop) { Run(lane, serve, std::move(stop)); });
        }
    };
    start(QuickThreadCount, m_quickLane, &ThumbnailService::ServeQuickly);
    start(SlowThreadCount, m_slowLane, &ThumbnailService::ServeSlowly);
}

ThumbnailService::~ThumbnailService()
{
    // All threads finish at the same time, instead of one after the other.
    for (auto& thread : m_threads)
    {
        thread.request_stop();
    }
}

void ThumbnailService::Request(ThumbnailRequest request, std::stop_token stop, Completion completed)
{
    Add(m_quickLane, {std::move(request), std::move(stop), std::move(completed)});
}

void ThumbnailService::Add(Lane& lane, PendingRequest request)
{
    {
        const std::scoped_lock lock{m_mutex};
        // Fast scrolling leaves many abandoned requests behind.
        std::erase_if(lane.pending,
                      [](const PendingRequest& waiting) { return waiting.stop.stop_requested(); });
        lane.pending.push_back(std::move(request));
    }
    lane.requestAdded.notify_one();
}

void ThumbnailService::Run(Lane& lane, Work serve, std::stop_token stop)
{
    try
    {
        // Many thumbnail providers of other programs require a single-threaded apartment.
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        while (true)
        {
            PendingRequest request;
            {
                std::unique_lock lock{m_mutex};
                if (!lane.requestAdded.wait(lock, stop, [&lane] { return !lane.pending.empty(); }))
                {
                    return;
                }
                request = std::move(lane.pending.back());
                lane.pending.pop_back();
            }
            try
            {
                if (!request.stop.stop_requested())
                {
                    (this->*serve)(request);
                }
            }
            catch (...)
            {
                // One failed thumbnail must not end the thread for all later ones.
                m_onUnexpectedError();
            }
        }
    }
    catch (...)
    {
        m_onUnexpectedError();
    }
}

void ThumbnailService::ServeQuickly(PendingRequest& request)
{
    if (!request.request.mayReadContent)
    {
        const DWORD attributes = GetFileAttributesW(request.request.path.c_str());
        request.request.mayReadContent =
            attributes != INVALID_FILE_ATTRIBUTES && slipway::HasLocalContent(attributes);
    }
    if (auto known = FindInCache(request.request))
    {
        Complete(request, std::move(known));
        return;
    }
    if (!*request.request.mayReadContent)
    {
        Complete(request, TypeIcon(request.request));
        return;
    }
    if (IsImageFile(request.request.path) || IsSvgFile(request.request.path))
    {
        Complete(request, LoadAndKeep(request.request));
        return;
    }
    if (auto shortcut = ReadShortcut(request.request.path);
        shortcut && shortcut->isFolder && !shortcut->hasOwnIcon)
    {
        Thumbnail thumbnail;
        thumbnail.linkedFolder = std::move(shortcut->target);
        Complete(request, std::make_shared<const Thumbnail>(std::move(thumbnail)));
        return;
    }
    if (auto stored = FindStoredThumbnail(request.request))
    {
        AddToCache(request.request, stored);
        Complete(request, std::move(stored));
        return;
    }
    const auto icon = TypeIcon(request.request);
    if (!icon.HasValue())
    {
        Complete(request, icon);
        return;
    }
    Thumbnail placeholder = *icon.Value();
    placeholder.isPlaceholder = true;
    Complete(request, std::make_shared<const Thumbnail>(std::move(placeholder)));
    Add(m_slowLane, std::move(request));
}

void ThumbnailService::ServeSlowly(PendingRequest& request)
{
    Complete(request, LoadAndKeep(request.request));
}

void ThumbnailService::Complete(const PendingRequest& request,
                                slipway::Result<std::shared_ptr<const Thumbnail>> result)
{
    if (!request.stop.stop_requested())
    {
        request.completed(std::move(result));
    }
}

slipway::Result<std::shared_ptr<const Thumbnail>> ThumbnailService::LoadAndKeep(
    const ThumbnailRequest& request)
{
    auto result = LoadThumbnail(request);
    if (result.HasValue())
    {
        AddToCache(request, result.Value());
    }
    return result;
}

slipway::Result<std::shared_ptr<const Thumbnail>> ThumbnailService::TypeIcon(const ThumbnailRequest& request)
{
    const std::pair key{std::filesystem::path{request.path}.extension().wstring(), request.pixelSize};
    {
        const std::scoped_lock lock{m_mutex};
        if (const auto known = m_typeIcons.find(key); known != m_typeIcons.end())
        {
            return known->second;
        }
    }
    auto icon = LoadTypeIcon(key.first, key.second);
    if (icon.HasValue())
    {
        const std::scoped_lock lock{m_mutex};
        // Resizing tiles asks for many sizes. Loading an icon again takes only milliseconds.
        if (m_typeIcons.size() >= MaximumTypeIcons)
        {
            m_typeIcons.clear();
        }
        m_typeIcons.insert_or_assign(key, icon.Value());
    }
    return icon;
}

std::shared_ptr<const Thumbnail> ThumbnailService::FindInCache(const ThumbnailRequest& request)
{
    const std::scoped_lock lock{m_mutex};
    const auto entry = std::ranges::find(m_cache, request, &CacheEntry::request);
    if (entry == m_cache.end())
    {
        return nullptr;
    }
    m_cache.splice(m_cache.begin(), m_cache, entry);
    return entry->thumbnail;
}

void ThumbnailService::AddToCache(const ThumbnailRequest& request, std::shared_ptr<const Thumbnail> thumbnail)
{
    const std::scoped_lock lock{m_mutex};
    m_cacheSize += thumbnail->pixels.size();
    m_cache.push_front({request, std::move(thumbnail)});
    while (m_cacheSize > CacheCapacity)
    {
        m_cacheSize -= m_cache.back().thumbnail->pixels.size();
        m_cache.pop_back();
    }
}

} // namespace skerry
