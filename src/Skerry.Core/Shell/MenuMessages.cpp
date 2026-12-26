#include "MenuMessages.h"

#include <cstring>
#include <type_traits>
#include <utility>

#include <wil/result.h>
#include <wil/safecast.h>

namespace skerry
{

namespace
{

constexpr uint32_t LargestMessage = 64 * 1024 * 1024;

class Writer
{
public:
    template <typename Value> void Add(Value value)
    {
        static_assert(std::is_arithmetic_v<Value>);
        AddBytes(&value, sizeof(value));
    }

    void AddBytes(const void* bytes, size_t count)
    {
        const auto* const first = static_cast<const uint8_t*>(bytes);
        m_bytes.insert(m_bytes.end(), first, first + count);
    }

    void AddText(const std::wstring& text)
    {
        Add(wil::safe_cast<uint32_t>(text.size()));
        AddBytes(text.data(), text.size() * sizeof(wchar_t));
    }

    [[nodiscard]] const std::vector<uint8_t>& Bytes() const noexcept
    {
        return m_bytes;
    }

private:
    std::vector<uint8_t> m_bytes;
};

// After reading beyond the end, everything is 0 or empty, and IsComplete is false.
class Reader
{
public:
    explicit Reader(std::vector<uint8_t> bytes) : m_bytes{std::move(bytes)} {}

    template <typename Value> Value Take()
    {
        static_assert(std::is_arithmetic_v<Value>);
        Value value{};
        if (const uint8_t* const source = TakeBytes(sizeof(value)))
        {
            std::memcpy(&value, source, sizeof(value));
        }
        return value;
    }

    const uint8_t* TakeBytes(size_t count)
    {
        if (count > m_bytes.size() - m_position)
        {
            m_isBroken = true;
            m_position = m_bytes.size();
            return nullptr;
        }
        return m_bytes.data() + std::exchange(m_position, m_position + count);
    }

    std::wstring TakeText()
    {
        std::wstring text;
        const auto length = Take<uint32_t>();
        if (const uint8_t* const source = TakeBytes(length * sizeof(wchar_t)))
        {
            text.resize(length);
            std::memcpy(text.data(), source, length * sizeof(wchar_t));
        }
        return text;
    }

    [[nodiscard]] bool IsBroken() const noexcept
    {
        return m_isBroken;
    }

    [[nodiscard]] bool IsComplete() const noexcept
    {
        return !m_isBroken && m_position == m_bytes.size();
    }

private:
    std::vector<uint8_t> m_bytes;
    size_t m_position{};
    bool m_isBroken{};
};

void AddEntries(Writer& writer, const std::vector<ForeignEntry>& entries)
{
    writer.Add(wil::safe_cast<uint32_t>(entries.size()));
    for (const ForeignEntry& entry : entries)
    {
        writer.Add(entry.command);
        writer.AddText(entry.text);
        writer.AddText(entry.verb);
        writer.Add(entry.isEnabled);
        writer.Add(entry.isChecked);
        writer.Add(entry.isSeparator);
        const Thumbnail icon = entry.icon ? *entry.icon : Thumbnail{};
        writer.Add(icon.size.width);
        writer.Add(icon.size.height);
        writer.AddBytes(icon.pixels.data(), icon.pixels.size());
        AddEntries(writer, entry.children);
    }
}

std::vector<ForeignEntry> TakeEntries(Reader& reader)
{
    std::vector<ForeignEntry> entries;
    const auto count = reader.Take<uint32_t>();
    for (uint32_t index = 0; index < count && !reader.IsBroken(); ++index)
    {
        ForeignEntry entry{.command = reader.Take<uint32_t>()};
        entry.text = reader.TakeText();
        entry.verb = reader.TakeText();
        entry.isEnabled = reader.Take<bool>();
        entry.isChecked = reader.Take<bool>();
        entry.isSeparator = reader.Take<bool>();
        slipway::PixelSize size;
        size.width = reader.Take<int>();
        size.height = reader.Take<int>();
        constexpr int Largest = 4096;
        if (size.width > 0 && size.height > 0 && size.width <= Largest && size.height <= Largest)
        {
            const size_t length = static_cast<size_t>(size.width) * size.height * 4;
            if (const uint8_t* const pixels = reader.TakeBytes(length))
            {
                auto icon = std::make_shared<Thumbnail>();
                icon->size = size;
                icon->pixels.assign(pixels, pixels + length);
                entry.icon = std::move(icon);
            }
        }
        entry.children = TakeEntries(reader);
        entries.push_back(std::move(entry));
    }
    return entries;
}

bool WriteAll(HANDLE pipe, const void* bytes, uint32_t count)
{
    DWORD written = 0;
    // The other side may have crashed, which is not an error of this one.
    return WriteFile(pipe, bytes, count, &written, nullptr) && written == count;
}

bool ReadAll(HANDLE pipe, uint8_t* bytes, uint32_t count)
{
    while (count > 0)
    {
        DWORD read = 0;
        if (!ReadFile(pipe, bytes, count, &read, nullptr) || read == 0)
        {
            return false;
        }
        bytes += read;
        count -= read;
    }
    return true;
}

bool SendBytes(HANDLE pipe, const std::vector<uint8_t>& bytes)
{
    const auto length = wil::safe_cast<uint32_t>(bytes.size());
    return length <= LargestMessage && WriteAll(pipe, &length, sizeof(length)) &&
           WriteAll(pipe, bytes.data(), length);
}

std::optional<Reader> Receive(HANDLE pipe)
{
    uint32_t length = 0;
    if (!ReadAll(pipe, reinterpret_cast<uint8_t*>(&length), sizeof(length)) || length > LargestMessage)
    {
        return std::nullopt;
    }
    std::vector<uint8_t> bytes(length);
    if (!ReadAll(pipe, bytes.data(), length))
    {
        return std::nullopt;
    }
    return Reader{std::move(bytes)};
}

} // namespace

bool Send(HANDLE pipe, const MenuHostRequest& request)
{
    Writer writer;
    writer.Add(request.menu.has_value());
    writer.Add(request.command);
    if (request.menu)
    {
        writer.Add(wil::safe_cast<uint32_t>(request.menu->paths.size()));
        for (const std::wstring& path : request.menu->paths)
        {
            writer.AddText(path);
        }
        writer.Add(request.menu->isBackground);
        writer.Add(request.menu->position.x);
        writer.Add(request.menu->position.y);
    }
    return SendBytes(pipe, writer.Bytes());
}

bool Send(HANDLE pipe, const MenuHostReply& reply)
{
    Writer writer;
    AddEntries(writer, reply.entries);
    writer.Add(reply.error.has_value());
    if (reply.error)
    {
        writer.Add(static_cast<int>(reply.error->kind));
        writer.Add(reply.error->code);
        writer.AddText(reply.error->path);
    }
    return SendBytes(pipe, writer.Bytes());
}

std::optional<MenuHostRequest> ReceiveRequest(HANDLE pipe)
{
    auto reader = Receive(pipe);
    if (!reader)
    {
        return std::nullopt;
    }
    MenuHostRequest request;
    const bool hasMenu = reader->Take<bool>();
    request.command = reader->Take<uint32_t>();
    if (hasMenu)
    {
        ShellMenuRequest menu;
        const auto count = reader->Take<uint32_t>();
        for (uint32_t index = 0; index < count && !reader->IsBroken(); ++index)
        {
            menu.paths.push_back(reader->TakeText());
        }
        menu.isBackground = reader->Take<bool>();
        menu.position.x = reader->Take<LONG>();
        menu.position.y = reader->Take<LONG>();
        request.menu = std::move(menu);
    }
    return reader->IsComplete() ? std::optional{std::move(request)} : std::nullopt;
}

std::optional<MenuHostReply> ReceiveReply(HANDLE pipe)
{
    auto reader = Receive(pipe);
    if (!reader)
    {
        return std::nullopt;
    }
    MenuHostReply reply{.entries = TakeEntries(*reader)};
    if (reader->Take<bool>())
    {
        slipway::FileError error{};
        error.kind = static_cast<slipway::FileErrorKind>(reader->Take<int>());
        error.code = reader->Take<unsigned long>();
        error.path = reader->TakeText();
        reply.error = std::move(error);
    }
    return reader->IsComplete() ? std::optional{std::move(reply)} : std::nullopt;
}

} // namespace skerry
