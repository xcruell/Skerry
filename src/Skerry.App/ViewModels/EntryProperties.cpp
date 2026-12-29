#include "pch.h"
#include "ViewModels/EntryProperties.h"

#include "Domain/FileItemFormatter.h"
#include "Domain/FileTypes.h"
#include "Slipway.Core/Shell/LinkTarget.h"
#include "Slipway/Composition/UiThread.h"

namespace skerry
{

namespace
{

EntryProperties::Facts ReadFacts(const std::vector<std::wstring>& paths, const std::stop_token& stop)
{
    EntryProperties::Facts facts;
    for (const std::wstring& path : paths)
    {
        if (stop.stop_requested())
        {
            return facts;
        }
        auto details = ReadDetails(path);
        if (!details.HasValue())
        {
            facts.error = details.Error();
            return facts;
        }
        facts.types.insert(DescribeType(details.Value().item));
        facts.entries.push_back(std::move(details).Value());
    }
    if (paths.size() == 1 && HasExtension(paths.front(), L".lnk"))
    {
        // Shortcuts to something else than a file have no target that could be shown.
        if (auto target = slipway::FindLinkTarget(paths.front()); target.HasValue())
        {
            facts.linkTarget = std::move(target).Value();
        }
    }
    return facts;
}

} // namespace

EntryProperties::EntryProperties(slipway::ShellThread& thread, slipway::ErrorReporter& errors) noexcept
    : m_thread{thread}, m_errors{errors}
{
}

EntryProperties::~EntryProperties()
{
    // The program would wait for a large file otherwise.
    Stop();
}

void EntryProperties::Ask(Request request)
{
    m_asked(std::move(request));
}

winrt::event_token EntryProperties::Asked(RequestHandler const& handler)
{
    return m_asked.add(handler);
}

void EntryProperties::Asked(winrt::event_token const& token) noexcept
{
    m_asked.remove(token);
}

void EntryProperties::Stop()
{
    m_running.request_stop();
}

std::stop_token EntryProperties::Restart()
{
    Stop();
    m_running = {};
    return m_running.get_token();
}

std::function<void(std::function<void()>)> EntryProperties::AnswerHere(std::stop_token stop) const
{
    return [stop = std::move(stop), &errors = m_errors,
            dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()](
               std::function<void()> action) {
        slipway::PostToUiThread(dispatcher, [stop, &errors, action = std::move(action)] {
            if (!stop.stop_requested())
            {
                errors.Guard(L"Properties", action);
            }
        });
    };
}

void EntryProperties::Read(std::vector<std::wstring> paths, Answers answers)
{
    const std::stop_token stop = Restart();
    m_thread.Post([paths = std::move(paths), answers = std::move(answers), stop, answer = AnswerHere(stop)] {
        const auto facts = std::make_shared<const Facts>(ReadFacts(paths, stop));
        answer([read = answers.read, facts] { read(*facts); });
        const bool isSingleFile = facts->entries.size() == 1 && !facts->entries.front().item.isFolder;
        if (facts->error || isSingleFile)
        {
            return;
        }
        const auto tell = [&](const ContentSize& size, bool isComplete) {
            answer([counted = answers.counted, size, isComplete] { counted(size, isComplete); });
        };
        if (const auto size =
                CountContent(paths, stop, [&](const ContentSize& soFar) { tell(soFar, false); }))
        {
            tell(*size, true);
        }
    });
}

void EntryProperties::CalculateChecksum(std::wstring path, ChecksumAnswers answers)
{
    const std::stop_token stop = Restart();
    m_thread.Post([path = std::move(path), answers = std::move(answers), stop, answer = AnswerHere(stop)] {
        const auto checksum = skerry::CalculateChecksum(path, stop, [&](double share) {
            answer([progressed = answers.progressed, share] { progressed(share); });
        });
        if (checksum)
        {
            answer([calculated = answers.calculated, result = *checksum] { calculated(result); });
        }
    });
}

} // namespace skerry
