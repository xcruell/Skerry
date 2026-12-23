#pragma once

#include <condition_variable>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

#include "Platform/ShellThread.h"
#include "Shell/ThumbnailLoader.h"

namespace skerry
{

// Loads thumbnails in the background and keeps the most recent ones.
class ThumbnailService
{
public:
    using Completion = std::function<void(Result<std::shared_ptr<const Thumbnail>>)>;

    explicit ThumbnailService(UnexpectedErrorHandler onUnexpectedError);
    // Waits for running requests. Waiting ones are discarded.
    ~ThumbnailService();
    ThumbnailService(const ThumbnailService&) = delete;
    ThumbnailService& operator=(const ThumbnailService&) = delete;

    // completed runs on a background thread, or never if stop is requested first.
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

    void Run(std::stop_token stop);
    void Serve(const PendingRequest& pending);
    [[nodiscard]] std::shared_ptr<const Thumbnail> FindInCache(const ThumbnailRequest& request);
    void AddToCache(const ThumbnailRequest& request, std::shared_ptr<const Thumbnail> thumbnail);

    UnexpectedErrorHandler m_onUnexpectedError;
    std::mutex m_mutex;
    std::condition_variable_any m_requestAdded;
    std::vector<PendingRequest> m_pending;
    // Most recently used first.
    std::list<CacheEntry> m_cache;
    // Last member: the threads use all others.
    std::vector<std::jthread> m_threads;
};

} // namespace skerry
