#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace skerry
{

// What Skerry should do at its start apart from opening its window. During an update, the old and the new
// version start each other with these.
struct StartOptions
{
    // The new version was started from its download folder and replaces the old one.
    struct Installation
    {
        // The outer Skerry.exe of the old version.
        std::filesystem::path program;
        // The old version, which has to end first.
        unsigned long processId{};
    };
    std::optional<Installation> installation;
    // The process that has just installed this version. Its download folder is no longer needed.
    std::optional<unsigned long> finishedInstaller;
    // False if the user has closed Skerry and does not expect it to come back after the update.
    bool opensWindow{true};

    [[nodiscard]] static StartOptions Parse(const wchar_t* commandLine);
    // Everything behind the program name.
    [[nodiscard]] std::wstring Arguments() const;
};

} // namespace skerry
