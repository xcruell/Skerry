#include <exception>
#include <filesystem>
#include <format>
#include <string>

#include <Windows.h>
#include <wil/result.h>

#include "Language/Language.h"
#include "Platform/EmbeddedProgram.h"
#include "Platform/KnownFolders.h"
#include "Platform/ProgramLayout.h"
#include "Platform/ProgramStart.h"

namespace
{

// Empty if Skerry has been started.
std::wstring StartSkerry(const std::wstring& arguments)
{
    using namespace skerry;

    UseLanguage(ChooseLanguage({}, WindowsLanguages()));
    std::filesystem::path folder = ProgramDirectory();
    if (const auto embedded = FindEmbeddedProgram())
    {
        folder = UnpackedProgramDirectory() / embedded->id;
        if (const auto error = Unpack(*embedded, folder))
        {
            return error->Message();
        }
    }
    const auto program = folder / AppFolderName / ProgramName;
    const auto error = StartProgram(program, arguments);
    if (!error)
    {
        return {};
    }
    // Usually because somebody started this program from within the zip file.
    return error->kind == FileErrorKind::NotFound ? CurrentTexts().programMissing(program.wstring())
                                                  : error->Message();
}

int ShowError(const std::wstring& message)
{
    // If not even this works, nothing is left to try.
    static_cast<void>(MessageBoxW(nullptr, message.c_str(), L"Skerry", MB_OK | MB_ICONERROR));
    return EXIT_FAILURE;
}

} // namespace

// Lies next to the folder app and starts the real Skerry in there. As a single program, it contains that
// folder and unpacks it before the first start.
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ PWSTR arguments, _In_ int)
{
    try
    {
        const std::wstring message = StartSkerry(arguments);
        return message.empty() ? EXIT_SUCCESS : ShowError(message);
    }
    catch (const wil::ResultException& error)
    {
        return ShowError(skerry::CurrentTexts().windowsError(
            std::format(L"0x{:08X}", static_cast<uint32_t>(error.GetErrorCode()))));
    }
    catch (const std::exception&)
    {
        return ShowError(skerry::CurrentTexts().unknownError());
    }
}
