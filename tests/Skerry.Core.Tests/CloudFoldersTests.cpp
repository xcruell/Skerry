#include <format>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>
#include <sddl.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/token_helpers.h>

#include "Shell/CloudFolders.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

// Registrations that nobody else reads.
class TestRegistrations
{
public:
    TestRegistrations()
    {
        Clear();
    }
    ~TestRegistrations()
    {
        Clear();
    }
    TestRegistrations(const TestRegistrations&) = delete;
    TestRegistrations& operator=(const TestRegistrations&) = delete;

    [[nodiscard]] CloudRegistrations Places() const
    {
        return {m_path + L"\\Entries", m_path + L"\\Classes", HKEY_CURRENT_USER, m_path + L"\\SyncRoots"};
    }

    void AddEntry(const std::wstring& id, const wchar_t* name, const wchar_t* targetName,
                  const std::wstring& target) const
    {
        Write(L"\\Entries\\" + id, nullptr, name);
        Write(L"\\Classes\\" + id, nullptr, name);
        Write(L"\\Classes\\" + id + L"\\Instance\\InitPropertyBag", targetName, target, REG_EXPAND_SZ);
    }

    void AddSyncRoot(const std::wstring& id, const wchar_t* name, const std::wstring& user,
                     const std::wstring& folder) const
    {
        Write(L"\\SyncRoots\\" + id, L"DisplayNameResource", name);
        Write(L"\\SyncRoots\\" + id + L"\\UserSyncRoots", user.c_str(), folder);
    }

private:
    void Write(const std::wstring& key, const wchar_t* name, const std::wstring& text,
               DWORD type = REG_SZ) const
    {
        THROW_IF_WIN32_ERROR(RegSetKeyValueW(HKEY_CURRENT_USER, (m_path + key).c_str(), name, type,
                                             text.c_str(),
                                             static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t))));
    }
    void Clear() const
    {
        RegDeleteTreeW(HKEY_CURRENT_USER, m_path.c_str());
    }

    std::wstring m_path{std::format(L"Software\\SkerryTest-cloud-{}", GetCurrentProcessId())};
};

std::wstring CurrentUser()
{
    const auto user = wil::get_token_information<TOKEN_USER>();
    wil::unique_hlocal_string id;
    THROW_IF_WIN32_BOOL_FALSE(ConvertSidToStringSidW(user->User.Sid, &id));
    return id.get();
}

} // namespace

TEST_CLASS(CloudFoldersTests)
{
public:
    TEST_METHOD(NothingRegisteredIsNoError)
    {
        const TestRegistrations registrations;
        Assert::IsTrue(ReadCloudRegistrations(registrations.Places()).empty());
    }

    TEST_METHOD(FindsBothKindsOfRegistrationsOnce)
    {
        const TestRegistrations registrations;
        const TestFolder folder;
        for (const wchar_t* name : {L"One", L"Two"})
        {
            std::filesystem::create_directory(folder.Path() / name);
        }
        const std::wstring one = (folder.Path() / L"One").wstring();
        const std::wstring two = (folder.Path() / L"Two").wstring();
        registrations.AddEntry(L"{1}", L"Cloud one", L"TargetFolderPath", one);
        registrations.AddEntry(L"{2}", L"Removed", L"TargetFolderPath", (folder.Path() / L"Gone").wstring());
        registrations.AddEntry(L"{3}", L"No folder", L"TargetKnownFolder", L"nonsense");
        registrations.AddSyncRoot(L"One!x!1", L"The same", CurrentUser(), one + L"\\");
        registrations.AddSyncRoot(L"Two!x!1", L"", CurrentUser(), two);
        registrations.AddSyncRoot(L"Two!x!2", L"Of somebody else", L"S-1-5-18", folder.Path().wstring());

        const std::vector<PinnedFolder> expected{{L"Cloud one", one}, {L"Two", two}};
        Assert::IsTrue(ReadCloudRegistrations(registrations.Places()) == expected);
    }

    TEST_METHOD(UnderstandsVariablesAndKnownFolders)
    {
        const TestRegistrations registrations;
        registrations.AddEntry(L"{1}", L"Variable", L"TargetFolderPath", L"%SystemRoot%");
        // The folder for program files.
        registrations.AddEntry(L"{2}", L"Known", L"TargetKnownFolder",
                               L"{6D809377-6AF0-444b-8957-A3773F02200E}");
        const auto folders = ReadCloudRegistrations(registrations.Places());
        Assert::AreEqual(size_t{2}, folders.size());
        Assert::AreEqual(std::wstring::npos, folders[0].path.find(L'%'));
        Assert::AreEqual(L"Known", folders[1].name.c_str());
    }
};

} // namespace skerry::tests
