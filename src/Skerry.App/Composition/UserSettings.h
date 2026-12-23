#pragma once

#include "Composition/ErrorReporter.h"
#include "Settings/SettingsStore.h"

namespace skerry
{

// The settings while Skerry is running, shared by everything that has some. Use it only on the UI thread.
class UserSettings
{
public:
    UserSettings(SettingsStore store, ErrorReporter& errors);
    UserSettings(const UserSettings&) = delete;
    UserSettings& operator=(const UserSettings&) = delete;

    [[nodiscard]] const Settings& Current() const noexcept;
    // Saves shortly afterwards, so that dragging a slider does not write a file for every step.
    void Change(const std::function<void(Settings&)>& change);
    // Saves changes that are still waiting. Call it before the program ends.
    void SaveNow();

private:
    SettingsStore m_store;
    ErrorReporter& m_errors;
    Settings m_settings;
    bool m_hasUnsavedChanges{};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_saveTimer{nullptr};
};

} // namespace skerry
