#pragma once

#include <filesystem>

namespace skerry::tests
{

// A fresh, empty folder below %TEMP%\SkerryTest that is removed again at the end of the test.
// Tests must not touch files anywhere else.
class TestFolder
{
public:
    TestFolder();
    ~TestFolder();
    TestFolder(const TestFolder&) = delete;
    TestFolder& operator=(const TestFolder&) = delete;

    [[nodiscard]] const std::filesystem::path& Path() const noexcept;

private:
    std::filesystem::path m_path;
};

} // namespace skerry::tests
