#include <CppUnitTest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace
{

namespace fs = std::filesystem;

std::string ReadSource(const fs::path& path)
{
    std::ifstream file{path, std::ios::binary};
    Assert::IsTrue(file.good(), path.c_str());
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

const fs::path Repository = fs::path{__FILE__}.parent_path().parent_path().parent_path();

// As in the build: the folder beside Skerry, or else the submodule.
fs::path Slipway()
{
    const fs::path beside = Repository.parent_path() / L"Slipway";
    return (fs::exists(beside) ? beside : Repository / L"external" / L"Slipway") / L"src" / L"Slipway";
}

const fs::path App = Repository / L"src" / L"Skerry.App";

std::set<std::string> FindAll(const std::string& text, const std::regex& pattern)
{
    std::set<std::string> found;
    for (std::sregex_iterator match{text.begin(), text.end(), pattern}, end; match != end; ++match)
    {
        found.insert((*match)[1].str());
    }
    return found;
}

} // namespace

// Names that nobody checks while building. A wrong one shows only when somebody opens that part of the
// program.
TEST_CLASS(ResourceNamesTests)
{
public:
    TEST_METHOD(EveryNamedIconIsCopiedBesideTheProgram)
    {
        const std::string project =
            ReadSource(App / L"Skerry.App.vcxproj") + ReadSource(Slipway() / L"Slipway.vcxitems");
        const auto names = FindAll(ReadSource(App / L"Themes" / L"Icons.h"),
                                   std::regex{R"re(L"((?:custom|fluent-color)/[a-z0-9-]+)")re"});
        Assert::IsFalse(names.empty());
        for (std::string name : names)
        {
            std::ranges::replace(name, '/', '\\');
            const std::string file = "icons\\" + name + ".svg";
            Assert::IsTrue(project.find(file) != std::string::npos,
                           std::wstring{file.begin(), file.end()}.c_str());
        }
    }

    TEST_METHOD(EveryColorAndStyleExists)
    {
        std::string text;
        for (const fs::path& folder : {App, Slipway()})
        {
            for (const auto& entry : fs::recursive_directory_iterator{folder})
            {
                if (entry.path().extension() == L".xaml" || entry.path().extension() == L".cpp")
                {
                    text += ReadSource(entry.path());
                }
            }
        }
        const auto known = FindAll(text, std::regex{R"re(x:Key="(\w+)")re"});
        std::set<std::string> used = FindAll(text, std::regex{R"re(\{(?:Theme|Static)Resource (\w+)\})re"});
        used.merge(FindAll(text, std::regex{R"re(ThemeResource<[^>]*>\(L"(\w+)")re"}));
        used.merge(FindAll(text, std::regex{R"re(L"(\w+Style)")re"}));
        // Those come with WinUI and Windows.
        std::erase_if(used, [](const std::string& name) {
            return name.starts_with("Default") || name.starts_with("System");
        });
        Assert::IsTrue(used.size() > 100);
        for (const std::string& name : used)
        {
            Assert::IsTrue(known.contains(name), std::wstring{name.begin(), name.end()}.c_str());
        }
    }
};

} // namespace skerry::tests
