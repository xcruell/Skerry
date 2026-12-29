#pragma once

#include "FileSystem/SpaceTree.h"
#include "Slipway/Composition/ErrorReporter.h"

namespace skerry
{

// What takes up the space in a folder. Belongs to the window, so that the result is still there when its page
// opens again. Use it only on the UI thread.
class SpaceMeasurement
{
public:
    explicit SpaceMeasurement(slipway::ErrorReporter& errors) noexcept;
    ~SpaceMeasurement();
    SpaceMeasurement(const SpaceMeasurement&) = delete;
    SpaceMeasurement& operator=(const SpaceMeasurement&) = delete;

    // Keeps the result if this folder was the last one.
    void Show(const slipway::FolderPath& folder);
    void Restart();
    // Other threads may go on for a moment, but nobody hears of it.
    void Stop();
    // After the user has deleted something, once everything is measured. Saves measuring all of it again.
    void Forget(const std::wstring& path) const;

    // Only after the first call of Show.
    [[nodiscard]] const slipway::FolderPath& Folder() const;
    // Another one after every restart.
    [[nodiscard]] std::shared_ptr<const SpaceTree> Tree() const noexcept;

private:
    static winrt::fire_and_forget WorkInBackground(std::shared_ptr<SpaceTree> tree, std::stop_token stop,
                                                   slipway::ErrorReporter& errors);

    slipway::ErrorReporter& m_errors;
    std::optional<slipway::FolderPath> m_folder;
    std::shared_ptr<SpaceTree> m_tree;
    std::stop_source m_running;
};

} // namespace skerry
