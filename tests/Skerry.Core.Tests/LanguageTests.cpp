#include <CppUnitTest.h>

#include <string>

#include <Windows.h>
#include <wil/resource.h>

#include "Slipway.Core/Domain/FileError.h"
#include "Domain/FileItemFormatter.h"
#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

const slipway::Language& Standard()
{
    return slipway::ChooseLanguage(L"en-US", {});
}

} // namespace

// That no text and no gap is missing is checked by the compiler.
TEST_CLASS(LanguageTests)
{
public:
    TEST_METHOD(TheChosenLanguageComesFirst)
    {
        Assert::AreEqual(L"ja-JP", slipway::ChooseLanguage(L"ja-JP", {L"de-DE"}).tag);
        // For example from the settings of a newer version of Skerry.
        Assert::AreEqual(L"de-DE", slipway::ChooseLanguage(L"xx-XX", {L"de-DE"}).tag);
    }

    TEST_METHOD(OtherwiseTheLanguagesOfWindowsDecide)
    {
        Assert::AreEqual(L"de-DE", slipway::ChooseLanguage({}, {L"de-CH", L"en-US"}).tag);
        Assert::AreEqual(L"fr-FR", slipway::ChooseLanguage({}, {L"ar-SA", L"fr-CA", L"en-US"}).tag);
        Assert::AreEqual(L"zh-CN", slipway::ChooseLanguage({}, {L"zh-Hant-TW"}).tag);
        Assert::AreEqual(L"en-US", slipway::ChooseLanguage({}, {L"ar-SA"}).tag);
        Assert::AreEqual(L"en-US", slipway::ChooseLanguage({}, {}).tag);
    }

    TEST_METHOD(WindowsNamesItsLanguages)
    {
        const auto languages = slipway::WindowsLanguages();
        Assert::IsFalse(languages.empty());
        for (const std::wstring& tag : languages)
        {
            Assert::IsTrue(IsValidLocaleName(tag.c_str()), tag.c_str());
        }
    }

    TEST_METHOD(AllTextsChangeWithTheLanguage)
    {
        const auto reset = wil::scope_exit([] { slipway::UseLanguage(Standard()); });
        for (const slipway::Language& language : slipway::AllLanguages())
        {
            Assert::IsTrue(IsValidLocaleName(language.tag), language.tag);
            slipway::UseLanguage(language);
            Assert::AreEqual(slipway::CurrentTexts().folder(), DescribeItem({.isFolder = true}, {}).c_str());
            Assert::AreEqual(language.texts->notFound(),
                             slipway::FileError{slipway::FileErrorKind::NotFound}.Message().c_str());
        }
    }

    TEST_METHOD(ValuesFillTheGapsInAnyOrder)
    {
        Assert::AreEqual(std::wstring{L"3 of 12 items"}, skerry::English.itemsShown(3, 12));
        Assert::AreEqual(std::wstring{L"12 個中 3 個の項目"}, skerry::Japanese.itemsShown(3, 12));
    }
};

} // namespace skerry::tests
