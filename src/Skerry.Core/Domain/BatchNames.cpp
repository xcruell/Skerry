#include "Domain/BatchNames.h"

#include <format>
#include <functional>
#include <set>

#include <Windows.h>

#include "Slipway.Core/Domain/FileName.h"
#include "Domain/PathMap.h"

namespace skerry
{

namespace
{

// change gets the name without its extension.
std::vector<std::wstring> ChangeNames(const std::vector<FileItem>& items,
                                      const std::function<std::wstring(const std::wstring& name)>& change)
{
    std::vector<std::wstring> names;
    for (const FileItem& item : items)
    {
        const size_t length = slipway::LengthWithoutExtension(item.name, item.isFolder);
        names.push_back(change(item.name.substr(0, length)) + item.name.substr(length));
    }
    return names;
}

slipway::FileError Refuse(slipway::FileErrorKind kind, DWORD code, const std::wstring& name)
{
    return {kind, code, name};
}

} // namespace

std::vector<std::wstring> NumberedNames(const std::vector<FileItem>& items, const std::wstring& pattern,
                                        int first)
{
    const bool hasPlaceholder = pattern.find_first_of(L"*#") != std::wstring::npos;
    const std::wstring used = hasPlaceholder ? pattern : pattern + L" #";
    int number = first;
    return ChangeNames(items, [&](const std::wstring& oldName) {
        std::wstring name;
        for (size_t index = 0; index < used.size();)
        {
            if (used[index] == L'#')
            {
                const size_t end = std::min(used.find_first_not_of(L'#', index), used.size());
                name += std::format(L"{:0{}}", number, end - index);
                index = end;
                continue;
            }
            name += used[index] == L'*' ? oldName : std::wstring{used[index]};
            ++index;
        }
        ++number;
        return name;
    });
}

std::vector<std::wstring> ReplacedNames(const std::vector<FileItem>& items, const std::wstring& text,
                                        const std::wstring& replacement)
{
    return ChangeNames(items, [&](std::wstring name) {
        for (size_t found = text.empty() ? std::wstring::npos : name.find(text); found != std::wstring::npos;
             found = name.find(text, found + replacement.size()))
        {
            name.replace(found, text.size(), replacement);
        }
        return name;
    });
}

slipway::Result<std::vector<size_t>> OrderRenamings(const std::vector<FileItem>& items,
                                                    const std::vector<std::wstring>& newNames,
                                                    const std::vector<std::wstring>& others)
{
    std::set<std::wstring, PathLess> taken{others.begin(), others.end()};
    PathMap<size_t> owners;
    for (size_t index = 0; index < items.size(); ++index)
    {
        owners.emplace(items[index].name, index);
        if (!slipway::IsValidFileName(newNames[index]))
        {
            return Refuse(slipway::FileErrorKind::InvalidName, ERROR_INVALID_NAME, newNames[index]);
        }
        if (!taken.insert(newNames[index]).second)
        {
            return Refuse(slipway::FileErrorKind::AlreadyExists, ERROR_ALREADY_EXISTS, newNames[index]);
        }
    }

    enum class Progress
    {
        Open,
        Waiting,
        Done,
    };
    std::vector<Progress> progress(items.size(), Progress::Open);
    std::vector<size_t> order;
    for (size_t start = 0; start < items.size(); ++start)
    {
        // Whoever still has the wanted name goes first, and so on.
        std::vector<size_t> waiting;
        for (size_t index = start; progress[index] == Progress::Open;)
        {
            progress[index] = Progress::Waiting;
            waiting.push_back(index);
            const auto owner = owners.find(newNames[index]);
            if (owner == owners.end() || owner->second == index)
            {
                break;
            }
            index = owner->second;
            if (progress[index] == Progress::Waiting)
            {
                // They want to exchange their names.
                return Refuse(slipway::FileErrorKind::AlreadyExists, ERROR_ALREADY_EXISTS, items[index].name);
            }
        }
        for (; !waiting.empty(); waiting.pop_back())
        {
            const size_t index = waiting.back();
            progress[index] = Progress::Done;
            if (newNames[index] != items[index].name)
            {
                order.push_back(index);
            }
        }
    }
    return order;
}

} // namespace skerry
