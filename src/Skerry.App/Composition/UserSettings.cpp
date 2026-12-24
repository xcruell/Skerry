#include "pch.h"
#include "Composition/UserSettings.h"

#include "Language/Language.h"

namespace skerry
{

namespace
{

constexpr std::wstring_view ErrorContext = L"Settings";
constexpr std::chrono::milliseconds SoonDelay{400};
constexpr std::chrono::seconds LaterDelay{20};

} // namespace

UserSettings::UserSettings(SettingsStore store, ErrorReporter& errors)
    : m_store{std::move(store)}, m_errors{errors}
{
    const Result<Settings> settings = m_store.Load();
    if (settings.HasValue())
    {
        m_settings = settings.Value();
        m_saved = m_settings;
    }
    else
    {
        // Nothing is left to protect in a damaged file.
        m_mayReplaceFile = settings.Error().code == ERROR_FILE_CORRUPT;
        m_errors.Report(ErrorContext,
                        std::format(L"{}\n{}", CurrentTexts().settingsNotRead(), settings.Error().Message()));
    }
    m_saveTimer = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer();
    m_saveTimer.IsRepeating(false);
    m_saveTimer.Tick([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { SaveNow(); }); });
}

const Settings& UserSettings::Current() const noexcept
{
    return m_settings;
}

void UserSettings::Change(const std::function<void(Settings&)>& change, SaveTime time)
{
    change(m_settings);
    m_hasUnsavedChanges = true;
    if (time == SaveTime::Soon)
    {
        m_saveTimer.Interval(SoonDelay);
        // Starting a running timer again extends it.
        m_saveTimer.Start();
    }
    else if (!m_saveTimer.IsRunning())
    {
        m_saveTimer.Interval(LaterDelay);
        m_saveTimer.Start();
    }
}

void UserSettings::SaveNow()
{
    m_saveTimer.Stop();
    if (!std::exchange(m_hasUnsavedChanges, false) || !m_mayReplaceFile)
    {
        return;
    }
    if (const std::optional<FileError> error = m_store.Save(m_settings, &m_saved))
    {
        m_errors.Report(ErrorContext,
                        std::format(L"{}\n{}", CurrentTexts().settingsNotSaved(), error->Message()));
        return;
    }
    m_saved = m_settings;
}

} // namespace skerry
