#include "ThumbnailService.h"

#include <algorithm>
#include <utility>

#include <objbase.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

constexpr int ThreadCount = 3;
// About 60 MB with tiles of 120 x 120 pixels.
constexpr size_t CacheCapacity = 1000;

} // namespace

ThumbnailService::ThumbnailService(UnexpectedErrorHandler onUnexpectedError)
    : m_onUnexpectedError{std::move(onUnexpectedError)}
{
    for (int i = 0; i < ThreadCount; ++i)
    {
        m_threads.emplace_back([this](std::stop_token stop) { Run(std::move(stop)); });
    }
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
    {
        const std::scoped_lock lock{m_mutex};
        // Fast scrolling leaves many abandoned requests behind.
        std::erase_if(m_pending, [](const PendingRequest& pending) { return pending.stop.stop_requested(); });
        m_pending.push_back({std::move(request), std::move(stop), std::move(completed)});
    }
    m_requestAdded.notify_one();
}

void ThumbnailService::Run(std::stop_token stop)
{
    try
    {
        // Many thumbnail providers of other programs require a single-threaded apartment.
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        while (true)
        {
            PendingRequest pending;
            {
                std::unique_lock lock{m_mutex};
                if (!m_requestAdded.wait(lock, stop, [this] { return !m_pending.empty(); }))
                {
                    return;
                }
                pending = std::move(m_pending.back());
                m_pending.pop_back();
            }
            try
            {
                Serve(pending);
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

void ThumbnailService::Serve(const PendingRequest& pending)
{
    if (pending.stop.stop_requested())
    {
        return;
    }
    auto thumbnail = FindInCache(pending.request);
    if (!thumbnail)
    {
        auto result = LoadThumbnail(pending.request);
        if (!result.HasValue())
        {
            if (!pending.stop.stop_requested())
            {
                pending.completed(std::move(result));
            }
            return;
        }
        thumbnail = std::move(result).Value();
        AddToCache(pending.request, thumbnail);
    }
    if (!pending.stop.stop_requested())
    {
        pending.completed(std::move(thumbnail));
    }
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
    m_cache.push_front({request, std::move(thumbnail)});
    if (m_cache.size() > CacheCapacity)
    {
        m_cache.pop_back();
    }
}

} // namespace skerry
