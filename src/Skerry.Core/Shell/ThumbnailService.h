#pragma once

#include <condition_variable>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

#include "Slipway.Core/Platform/ShellThread.h"
#include "Shell/ThumbnailLoader.h"

namespace skerry
{

// Loads thumbnails in the background and keeps the most recent ones.
//
// Some previews take seconds, for example of 3D models. They have their own threads, so that images and icons
// never wait for them.
class ThumbnailService
{
public:
    using Completion = std::function<void(slipway::Result<std::shared_ptr<const Thumbnail>>)>;

    explicit ThumbnailService(slipway::UnexpectedErrorHandler onUnexpectedError);
    // Waits for running requests. Waiting ones are discarded.
    ~ThumbnailService();
    ThumbnailService(const ThumbnailService&) = delete;
    ThumbnailService& operator=(const ThumbnailService&) = delete;

    // completed runs on a background thread, or never if stop is requested first. If the thumbnail takes
    // time, it runs with a placeholder before.
    // The newest request is served first: while scrolling, it belongs to what is visible now.
    void Request(ThumbnailRequest request, std::stop_token stop, Completion completed);

private:
    struct PendingRequest
    {
        ThumbnailRequest request;
        std::stop_token stop;
        Completion completed;
    };
    struct CacheEntry
    {
        ThumbnailRequest request;
        std::shared_ptr<const Thumbnail> thumbnail;
    };

    // Requests that wait for the same threads.
    struct Lane
    {
        std::vector<PendingRequest> pending;
        std::condition_variable_any requestAdded;
    };
    using Work = void (ThumbnailService::*)(PendingRequest&);

    void Add(Lane& lane, PendingRequest request);
    void Run(Lane& lane, Work serve, std::stop_token stop);
    void ServeQuickly(PendingRequest& request);
    void ServeSlowly(PendingRequest& request);
    static void Complete(const PendingRequest& request,
                         slipway::Result<std::shared_ptr<const Thumbnail>> result);
    [[nodiscard]] slipway::Result<std::shared_ptr<const Thumbnail>> LoadAndKeep(
        const ThumbnailRequest& request);
    [[nodiscard]] slipway::Result<std::shared_ptr<const Thumbnail>> TypeIcon(const ThumbnailRequest& request);
    [[nodiscard]] std::shared_ptr<const Thumbnail> FindInCache(const ThumbnailRequest& request);
    void AddToCache(const ThumbnailRequest& request, std::shared_ptr<const Thumbnail> thumbnail);

    slipway::UnexpectedErrorHandler m_onUnexpectedError;
    std::mutex m_mutex;
    Lane m_quickLane;
    Lane m_slowLane;
    // Most recently used first.
    std::list<CacheEntry> m_cache;
    // Bytes of all pixels in m_cache.
    size_t m_cacheSize{};
    // By extension and size.
    std::map<std::pair<std::wstring, int>, std::shared_ptr<const Thumbnail>> m_typeIcons;
    // Last member: the threads use all others.
    std::vector<std::jthread> m_threads;
};

} // namespace skerry
