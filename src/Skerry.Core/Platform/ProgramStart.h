#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "Domain/FileError.h"

namespace skerry
{

// Starts a program with its own folder as current folder, and does not wait for it.
[[nodiscard]] std::optional<FileError> StartProgram(const std::filesystem::path& program,
                                                    const std::wstring& arguments);

// Runs a command line tool without a window and waits for it. Any exit code but 0 counts as damaged input.
[[nodiscard]] std::optional<FileError> RunTool(const std::filesystem::path& program,
                                               const std::wstring& arguments);

// Returns at once if there is no such process any more.
void WaitForProcess(unsigned long processId);

// Whether another process than this one runs this program file.
[[nodiscard]] bool IsRunningElsewhere(const std::filesystem::path& program);

// A program that starts now may be ended at any moment.
[[nodiscard]] bool IsWindowsShuttingDown() noexcept;

} // namespace skerry
