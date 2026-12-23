#include "pch.h"
#include "Composition/UserSettings.h"

namespace skerry
{

namespace
{

constexpr std::wstring_view ErrorContext = L"Einstellungen";
constexpr std::chrono::milliseconds SaveDelay{400};

} // namespace

UserSettings::UserSettings(SettingsStore store, ErrorReporter& errors)
    : m_store{std::move(store)}, m_errors{errors}
{
    const Result<Settings> settings = m_store.Load();
    if (settings.HasValue())
    {
        m_settings = settings.Value();
    }
    else
    {
        m_errors.Report(ErrorContext,
                        L"Die Einstellungen konnten nicht gelesen werden. Skerry startet mit den "
                        L"Standardwerten.\n" +
                            settings.Error().Message());
    }
    m_saveTimer = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer();
    m_saveTimer.Interval(SaveDelay);
    m_saveTimer.IsRepeating(false);
    m_saveTimer.Tick([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { SaveNow(); }); });
}

const Settings& UserSettings::Current() const noexcept
{
    return m_settings;
}

void UserSettings::Change(const std::function<void(Settings&)>& change)
{
    change(m_settings);
    m_hasUnsavedChanges = true;
    // Starting a running timer again extends it.
    m_saveTimer.Start();
}

void UserSettings::SaveNow()
{
    m_saveTimer.Stop();
    if (!std::exchange(m_hasUnsavedChanges, false))
    {
        return;
    }
    if (const std::optional<FileError> error = m_store.Save(m_settings))
    {
        m_errors.Report(ErrorContext,
                        L"Die Einstellungen konnten nicht gespeichert werden.\n" + error->Message());
    }
}

} // namespace skerry
