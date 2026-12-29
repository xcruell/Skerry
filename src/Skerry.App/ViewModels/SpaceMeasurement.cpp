#include "pch.h"
#include "ViewModels/SpaceMeasurement.h"

#include "Slipway/Composition/UiThread.h"

namespace skerry
{

SpaceMeasurement::SpaceMeasurement(slipway::ErrorReporter& errors) noexcept : m_errors{errors} {}

SpaceMeasurement::~SpaceMeasurement()
{
    Stop();
}

void SpaceMeasurement::Show(const slipway::FolderPath& folder)
{
    const bool isKnown = m_folder && slipway::IsSamePath(m_folder->Text(), folder.Text());
    if (!isKnown || !m_tree->Sum().isComplete)
    {
        m_folder = folder;
        Restart();
    }
}

void SpaceMeasurement::Restart()
{
    // Nearly all of the time goes into opening folders. With eight threads, 74000 of them took 1.6 s instead
    // of 2.5 s with four. More hardly helped, and the computer should stay usable.
    constexpr int Threads = 8;
    m_running.request_stop();
    m_running = {};
    const auto tree = std::make_shared<SpaceTree>(m_folder.value());
    m_tree = tree;
    for (int thread = 0; thread < Threads; ++thread)
    {
        WorkInBackground(tree, m_running.get_token(), m_errors);
    }
}

void SpaceMeasurement::Stop()
{
    m_running.request_stop();
}

void SpaceMeasurement::Forget(const std::wstring& path) const
{
    if (!m_tree->Forget(path))
    {
        m_errors.Log(L"Storage usage", L"A deleted entry was not in the list.");
    }
}

const slipway::FolderPath& SpaceMeasurement::Folder() const
{
    return m_folder.value();
}

std::shared_ptr<const SpaceTree> SpaceMeasurement::Tree() const noexcept
{
    return m_tree;
}

winrt::fire_and_forget SpaceMeasurement::WorkInBackground(std::shared_ptr<SpaceTree> tree,
                                                          std::stop_token stop,
                                                          slipway::ErrorReporter& errors)
{
    const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    co_await winrt::resume_background();
    try
    {
        tree->Work(stop);
    }
    catch (...)
    {
        slipway::PostToUiThread(dispatcher, [error = std::current_exception(), &errors] {
            errors.Guard(L"Storage usage", [&] { std::rethrow_exception(error); });
        });
    }
}

} // namespace skerry
