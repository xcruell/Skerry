#pragma once

#include <filesystem>
#include <mutex>
#include <string_view>

#include <Windows.h>
#include <wil/resource.h>

namespace skerry
{

enum class LogLevel
{
    Info,
    Warning,
    Error,
};

// Appends UTF-8 lines to one file per day, named by the day the program was started.
// Can be used from any thread. Throws if the log cannot be opened or written.
class Logger
{
public:
    explicit Logger(const std::filesystem::path& directory);

    // context names the operation, for example "Startup" or "Open folder".
    void Write(LogLevel level, std::wstring_view context, std::wstring_view message);

    [[nodiscard]] const std::filesystem::path& FilePath() const noexcept;

private:
    std::filesystem::path m_filePath;
    std::mutex m_mutex;
    wil::unique_hfile m_file;
};

} // namespace skerry
