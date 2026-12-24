#include <CppUnitTest.h>

#include <string>

#include <Windows.h>
#include <wil/resource.h>

#include "Domain/FileError.h"
#include "Domain/FileItemFormatter.h"
#include "Language/Language.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

const Language& English()
{
    return ChooseLanguage(L"en-US", {});
}

} // namespace

// That no text and no gap is missing is checked by the compiler.
TEST_CLASS(LanguageTests)
{
public:
    TEST_METHOD(TheChosenLanguageComesFirst)
    {
        Assert::AreEqual(L"ja-JP", ChooseLanguage(L"ja-JP", {L"de-DE"}).tag);
        // For example from the settings of a newer version of Skerry.
        Assert::AreEqual(L"de-DE", ChooseLanguage(L"xx-XX", {L"de-DE"}).tag);
    }

    TEST_METHOD(OtherwiseTheLanguagesOfWindowsDecide)
    {
        Assert::AreEqual(L"de-DE", ChooseLanguage({}, {L"de-CH", L"en-US"}).tag);
        Assert::AreEqual(L"fr-FR", ChooseLanguage({}, {L"nl-NL", L"fr-CA", L"en-US"}).tag);
        Assert::AreEqual(L"zh-CN", ChooseLanguage({}, {L"zh-Hant-TW"}).tag);
        Assert::AreEqual(L"en-US", ChooseLanguage({}, {L"nl-NL"}).tag);
        Assert::AreEqual(L"en-US", ChooseLanguage({}, {}).tag);
    }

    TEST_METHOD(WindowsNamesItsLanguages)
    {
        const auto languages = WindowsLanguages();
        Assert::IsFalse(languages.empty());
        for (const std::wstring& tag : languages)
        {
            Assert::IsTrue(IsValidLocaleName(tag.c_str()), tag.c_str());
        }
    }

    TEST_METHOD(AllTextsChangeWithTheLanguage)
    {
        const auto reset = wil::scope_exit([] { UseLanguage(English()); });
        for (const Language& language : AllLanguages())
        {
            Assert::IsTrue(IsValidLocaleName(language.tag), language.tag);
            UseLanguage(language);
            Assert::AreEqual(language.texts->folder(), DescribeItem({.isFolder = true}, {}).c_str());
            Assert::AreEqual(language.texts->notFound(),
                             FileError{FileErrorKind::NotFound}.Message().c_str());
        }
    }

    TEST_METHOD(ValuesFillTheGapsInAnyOrder)
    {
        Assert::AreEqual(std::wstring{L"3 of 12 items"}, English().texts->itemsShown(3, 12));
        const Language& japanese = ChooseLanguage(L"ja-JP", {});
        Assert::AreEqual(std::wstring{L"12 個中 3 個の項目"}, japanese.texts->itemsShown(3, 12));
    }
};

} // namespace skerry::tests
