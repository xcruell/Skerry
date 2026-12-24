#pragma once

#include <array>
#include <cstdint>

namespace skerry
{

// What the user can choose for the icon of a folder. Colors of their own are possible as well.
inline constexpr std::array<uint32_t, 11> FolderColors{0x3A9BF5, 0x2BB8C4, 0x3FA66B, 0x9BC53D,
                                                       0xF2C230, 0xF2793A, 0xE5484D, 0xF0627A,
                                                       0xC65BCF, 0x9A6BF5, 0x7C8DA3};

// Names of icons from Fluent Color. They are saved in the settings.
inline constexpr std::array FolderSymbols{
    L"star",        L"heart",        L"home",      L"briefcase",     L"book",       L"library",
    L"document",    L"image",        L"camera",    L"video",         L"headphones", L"mic",
    L"sport",       L"trophy",       L"food",      L"gift",          L"beach",      L"animal-paw-print",
    L"people",      L"person",       L"mail",      L"chat",          L"calendar",   L"clock",
    L"code",        L"database",     L"cloud",     L"globe",         L"wrench",     L"toolbox",
    L"paint-brush", L"puzzle-piece", L"lightbulb", L"coin-multiple", L"receipt",    L"shield",
    L"lock-closed"};

} // namespace skerry
