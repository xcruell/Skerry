#include <format>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>
#include <wil/registry.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Shell/ExplorerShortcut.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

constexpr const wchar_t* ExplorerKey = L"\\CLSID\\{52205fd8-5dfb-447d-801a-d0b52f2e83e1}";
constexpr const wchar_t* CommandKey = L"\\shell\\opennewwindow\\command";

// Classes that nobody uses, so that the real Win+E stays as it is.
class TestClasses
{
public:
    TestClasses()
    {
        Clear();
    }
    ~TestClasses()
    {
        Clear();
    }
    TestClasses(const TestClasses&) = delete;
    TestClasses& operator=(const TestClasses&) = delete;

    [[nodiscard]] const std::wstring& Path() const
    {
        return m_path;
    }
    [[nodiscard]] std::wstring Command() const
    {
        return m_path + ExplorerKey + CommandKey;
    }

    [[nodiscard]] bool Has(const std::wstring& key) const
    {
        wil::unique_hkey handle;
        return RegOpenKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, KEY_READ, &handle) == ERROR_SUCCESS;
    }

private:
    void Clear() const
    {
        RegDeleteTreeW(HKEY_CURRENT_USER, m_path.c_str());
    }

    std::wstring m_path{std::format(L"Software\\SkerryTest-{}", GetCurrentProcessId())};
};

} // namespace

TEST_CLASS(ExplorerShortcutTests)
{
public:
    TEST_METHOD(ItCanBeTurnedOnAndLeavesNothingBehind)
    {
        const TestClasses classes;
        const ExplorerShortcut shortcut{L"C:\\With space\\Skerry.exe", classes.Path()};
        Assert::IsFalse(shortcut.IsOn());
        Assert::IsFalse(shortcut.TurnOn().has_value());
        Assert::IsTrue(shortcut.IsOn());
        Assert::AreEqual(std::wstring{L"\"C:\\With space\\Skerry.exe\""},
                         wil::reg::get_value_string(HKEY_CURRENT_USER, classes.Command().c_str(), nullptr));
        Assert::AreEqual(
            std::wstring{},
            wil::reg::get_value_string(HKEY_CURRENT_USER, classes.Command().c_str(), L"DelegateExecute"));

        Assert::IsFalse(shortcut.TurnOff().has_value());
        Assert::IsFalse(shortcut.IsOn());
        Assert::IsFalse(classes.Has(classes.Path() + ExplorerKey));
        Assert::IsFalse(shortcut.TurnOff().has_value());
    }

    TEST_METHOD(AMovedSkerryCanTakeOver)
    {
        const TestClasses classes;
        const ExplorerShortcut old{L"C:\\Old\\Skerry.exe", classes.Path()};
        const ExplorerShortcut moved{L"D:\\New\\Skerry.exe", classes.Path()};
        Assert::IsFalse(old.TurnOn().has_value());
        Assert::IsFalse(moved.IsOn());
        Assert::IsFalse(moved.TurnOn().has_value());
        Assert::IsTrue(moved.IsOn());
        Assert::IsFalse(old.IsOn());
    }

    TEST_METHOD(OnlyTheCopyInTheFolderIsReplaced)
    {
        const TestClasses classes;
        const ExplorerShortcut old{L"C:\\Old\\0.3.0\\Skerry.exe", classes.Path()};
        const ExplorerShortcut installed{L"D:\\New\\Skerry.exe", classes.Path()};
        // Win+E is off and stays off.
        Assert::IsFalse(installed.TakeOverFrom(L"C:\\Old\\0.3.0").has_value());
        Assert::IsFalse(installed.IsOn());
        Assert::IsFalse(old.TurnOn().has_value());
        Assert::IsFalse(installed.TakeOverFrom(L"C:\\Old\\0.3").has_value());
        Assert::IsTrue(old.IsOn());
        Assert::IsFalse(installed.TakeOverFrom(L"C:\\Old\\0.3.0").has_value());
        Assert::IsTrue(installed.IsOn());
    }

    TEST_METHOD(OtherProgramsKeepTheirEntry)
    {
        const TestClasses classes;
        const std::wstring command = L"\"C:\\Other\\Commander.exe\"";
        wil::reg::set_value_string(HKEY_CURRENT_USER, classes.Command().c_str(), nullptr, command.c_str());
        const ExplorerShortcut shortcut{L"C:\\Skerry\\Skerry.exe", classes.Path()};
        Assert::IsTrue(shortcut.TurnOn().value().kind == slipway::FileErrorKind::AlreadyExists);
        Assert::IsFalse(shortcut.TurnOff().has_value());
        Assert::AreEqual(command,
                         wil::reg::get_value_string(HKEY_CURRENT_USER, classes.Command().c_str(), nullptr));
    }

    TEST_METHOD(ForeignValuesNextToItAreKept)
    {
        const TestClasses classes;
        const std::wstring shell = classes.Path() + ExplorerKey + L"\\shell";
        wil::reg::set_value_string(HKEY_CURRENT_USER, shell.c_str(), L"Foreign", L"value");
        const ExplorerShortcut shortcut{L"C:\\Skerry\\Skerry.exe", classes.Path()};
        Assert::IsFalse(shortcut.TurnOn().has_value());
        Assert::IsFalse(shortcut.TurnOff().has_value());
        Assert::AreEqual(std::wstring{L"value"},
                         wil::reg::get_value_string(HKEY_CURRENT_USER, shell.c_str(), L"Foreign"));
        Assert::IsFalse(classes.Has(shell + L"\\opennewwindow"));
    }
};

} // namespace skerry::tests
