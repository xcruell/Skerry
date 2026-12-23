#include "Logger.h"

#include <format>
#include <string>

#include <wil/filesystem.h>
#include <wil/result.h>
#include <wil/safecast.h>

namespace skerry
{

namespace
{

std::wstring_view LevelName(LogLevel level)
{
    switch (level)
    {
    case LogLevel::Info:
        return L"INFO";
    case LogLevel::Warning:
        return L"WARN";
    case LogLevel::Error:
        return L"ERROR";
    }
    FAIL_FAST();
}

// Keeps every entry on one line, so that a message cannot look like a separate entry.
std::wstring ToSingleLine(std::wstring_view text)
{
    std::wstring result;
    result.reserve(text.size());
    for (const wchar_t character : text)
    {
        if (character == L'\n')
        {
            result += L" | ";
        }
        else if (character != L'\r')
        {
            result += character;
        }
    }
    return result;
}

std::string ToUtf8(std::wstring_view text)
{
    const int sourceLength = wil::safe_cast<int>(text.size());
    const int length =
        WideCharToMultiByte(CP_UTF8, 0, text.data(), sourceLength, nullptr, 0, nullptr, nullptr);
    THROW_LAST_ERROR_IF(length == 0);
    std::string result(static_cast<size_t>(length), '\0');
    THROW_LAST_ERROR_IF(WideCharToMultiByte(CP_UTF8, 0, text.data(), sourceLength, result.data(), length,
                                            nullptr, nullptr) == 0);
    return result;
}

} // namespace

Logger::Logger(const std::filesystem::path& directory)
{
    SYSTEMTIME now{};
    GetLocalTime(&now);
    m_filePath = directory / std::format(L"skerry-{:04}-{:02}-{:02}.log", now.wYear, now.wMonth, now.wDay);

    THROW_IF_FAILED(wil::CreateDirectoryDeepNoThrow(directory.c_str()));

    // FILE_APPEND_DATA makes each write atomic, even if two instances of Skerry share the file.
    m_file.reset(CreateFileW(m_filePath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
    THROW_LAST_ERROR_IF(!m_file);
}

void Logger::Write(LogLevel level, std::wstring_view context, std::wstring_view message)
{
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const std::string line = ToUtf8(
        std::format(L"{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03} {:<5} [{}] [{}] {}\r\n", now.wYear,
                    now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds,
                    LevelName(level), GetCurrentThreadId(), ToSingleLine(context), ToSingleLine(message)));

    const std::scoped_lock lock{m_mutex};
    DWORD written = 0;
    THROW_IF_WIN32_BOOL_FALSE(
        WriteFile(m_file.get(), line.data(), wil::safe_cast<DWORD>(line.size()), &written, nullptr));
    THROW_HR_IF(HRESULT_FROM_WIN32(ERROR_WRITE_FAULT), written != line.size());
}

const std::filesystem::path& Logger::FilePath() const noexcept
{
    return m_filePath;
}

} // namespace skerry
