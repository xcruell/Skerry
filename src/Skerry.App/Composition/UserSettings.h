#pragma once

#include "Composition/ErrorReporter.h"
#include "Settings/SettingsStore.h"

namespace skerry
{

enum class SaveTime
{
    // After a moment, so that dragging a slider does not write a file for every step.
    Soon,
    // For what changes all the time and matters little, such as the open folders.
    Later,
};

// The settings while Skerry is running, shared by everything that has some. Use it only on the UI thread.
class UserSettings
{
public:
    UserSettings(SettingsStore store, ErrorReporter& errors);
    UserSettings(const UserSettings&) = delete;
    UserSettings& operator=(const UserSettings&) = delete;

    [[nodiscard]] const Settings& Current() const noexcept;
    void Change(const std::function<void(Settings&)>& change, SaveTime time = SaveTime::Soon);
    // Saves changes that are still waiting. Call it before the program ends.
    void SaveNow();

private:
    SettingsStore m_store;
    ErrorReporter& m_errors;
    Settings m_settings;
    // What the file contained when this window last read or wrote it.
    Settings m_saved;
    bool m_hasUnsavedChanges{};
    // False if the file could not be read, for example because it was in use. The default values must not
    // replace what the user has chosen.
    bool m_mayReplaceFile{true};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_saveTimer{nullptr};
};

} // namespace skerry
