#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace skerry
{

// A kind of file that can be created empty, or from a template.
struct NewFileType
{
    // With the dot, for example ".txt".
    std::wstring extension;
    // For example "Text Document".
    std::wstring name;
    // The new file is a copy of this one. Empty if there is none.
    std::wstring templateFile;
    // What the new file contains otherwise. Mostly nothing.
    std::vector<uint8_t> content;

    [[nodiscard]] bool operator==(const NewFileType&) const = default;
};

// What programs have registered for the menu "New" of the Windows Explorer, sorted by name. Text files are
// always there and come first. Looks at the types of all files, so it should not run on the UI thread.
[[nodiscard]] std::vector<NewFileType> ReadNewFileTypes();

} // namespace skerry
