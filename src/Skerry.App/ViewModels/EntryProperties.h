#pragma once

#include "FileSystem/EntryDetails.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway/Composition/ErrorReporter.h"

namespace skerry
{

// Finds out what the window with the properties of files and folders shows. Use it only on the UI thread,
// where all answers arrive too. There is only one such window, so reading something new ends what ran before.
class EntryProperties
{
public:
    struct Request
    {
        std::vector<std::wstring> paths;
        // Opens the window of Windows. Null if it cannot show these entries together.
        std::function<void()> showInWindows;
    };
    using RequestHandler = winrt::delegate<Request>;

    struct Facts
    {
        // In the order of the paths. Fewer if there was an error.
        std::vector<EntryDetails> entries;
        std::optional<slipway::FileError> error;
        // Names of the types, each only once.
        std::set<std::wstring> types;
        // Only for a single shortcut that leads to a file or folder.
        std::wstring linkTarget;
    };
    struct Answers
    {
        std::function<void(const Facts& facts)> read;
        // Comes several times. Never for a single file.
        std::function<void(const ContentSize& size, bool isComplete)> counted;
    };
    struct ChecksumAnswers
    {
        std::function<void(double share)> progressed;
        std::function<void(const slipway::Result<std::wstring>& checksum)> calculated;
    };

    // The thread can be blocked for a long time.
    EntryProperties(slipway::ShellThread& thread, slipway::ErrorReporter& errors) noexcept;
    ~EntryProperties();
    EntryProperties(const EntryProperties&) = delete;
    EntryProperties& operator=(const EntryProperties&) = delete;

    // The window shows them.
    void Ask(Request request);
    winrt::event_token Asked(RequestHandler const& handler);
    void Asked(winrt::event_token const& token) noexcept;

    void Read(std::vector<std::wstring> paths, Answers answers);
    void CalculateChecksum(std::wstring path, ChecksumAnswers answers);
    // No answers come any more.
    void Stop();

private:
    [[nodiscard]] std::stop_token Restart();
    // For the other thread: runs action on this one, unless it was stopped by then.
    [[nodiscard]] std::function<void(std::function<void()> action)> AnswerHere(std::stop_token stop) const;

    slipway::ShellThread& m_thread;
    slipway::ErrorReporter& m_errors;
    std::stop_source m_running;
    winrt::event<RequestHandler> m_asked;
};

} // namespace skerry
