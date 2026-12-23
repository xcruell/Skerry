#include "pch.h"
#include "Composition/ErrorReporter.h"

namespace skerry
{

std::wstring DescribeCurrentException()
{
    try
    {
        throw;
    }
    catch (const winrt::hresult_error& error)
    {
        return std::format(L"{} (0x{:08X})", std::wstring_view{error.message()},
                           static_cast<uint32_t>(error.code().value));
    }
    catch (const std::exception& error)
    {
        // Also covers wil::ResultException, whose text contains the error code and the source location.
        return std::wstring{winrt::to_hstring(error.what())};
    }
    catch (...)
    {
        return L"Unbekannter Fehler";
    }
}

ErrorReporter::ErrorReporter(Logger& logger) noexcept : m_logger{logger} {}

void ErrorReporter::Report(std::wstring_view context, std::wstring_view description) noexcept
{
    // noexcept on purpose: if even reporting fails, ending the program is better than hiding the error.
    std::wstring message{description};
    try
    {
        m_logger.Write(LogLevel::Error, context, description);
        message += std::format(L"\n\nProtokoll: {}", m_logger.FilePath().wstring());
    }
    catch (const wil::ResultException& error)
    {
        message += std::format(L"\n\nDas Protokoll konnte nicht geschrieben werden (0x{:08X}).",
                               static_cast<uint32_t>(error.GetErrorCode()));
    }

    // While the message is open, the window keeps running and may fail again. Those errors are only logged,
    // otherwise messages would pile up endlessly.
    if (!m_isShowingMessage.test_and_set())
    {
        const auto reset = wil::scope_exit([this] { m_isShowingMessage.clear(); });
        ShowMessage(context, message);
    }
}

void ErrorReporter::ReportCurrentException(std::wstring_view context) noexcept
{
    Report(context, DescribeCurrentException());
}

void ErrorReporter::ShowMessage(std::wstring_view context, std::wstring_view description)
{
    const std::wstring text = std::format(L"{}: Es ist ein Fehler aufgetreten.\n\n{}", context, description);
    THROW_LAST_ERROR_IF(MessageBoxW(nullptr, text.c_str(), L"Skerry", MB_OK | MB_ICONERROR | MB_TASKMODAL) ==
                        0);
}

} // namespace skerry
