// Only data, no WinUI: the tests check every style.
#include "ColorStyles.h"

namespace skerry
{

namespace
{

constexpr ColorValue Argb(uint32_t value)
{
    return {static_cast<uint8_t>(value >> 24), static_cast<uint8_t>(value >> 16),
            static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
}

constexpr ColorStyle Styles[]{
    {
        .id = L"skerry",
        .name = L"Skerry",
        .dark =
            {
                .windowBackground = Argb(0xFF0E151D),
                .surface = Argb(0xFF151F2A),
                .surfaceHover = Argb(0xFF223142),
                .textPrimary = Argb(0xFFE6EDF5),
                .textSecondary = Argb(0xFF9FB0C2),
                .selection = Argb(0xFF1D3F60),
                .track = Argb(0xFF2A3B4D),
                .previewPlate = Argb(0xFF3B4C5E),
                .accent = Argb(0xFF3A9BF5),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x403A9BF5),
                .cornerGlow = Argb(0x302CC9B5),
            },
        .light =
            {
                .windowBackground = Argb(0xFFE6ECF3),
                .surface = Argb(0xFFF6F9FC),
                .surfaceHover = Argb(0xFFD3DDE8),
                .textPrimary = Argb(0xFF17222E),
                .textSecondary = Argb(0xFF4A5B6D),
                .selection = Argb(0xFFCBE2F9),
                .track = Argb(0xFFD3DDE8),
                .previewPlate = Argb(0xFFC3CFDB),
                .accent = Argb(0xFF1F7AD1),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x383A9BF5),
                .cornerGlow = Argb(0x332CC9B5),
            },
    },
    {
        .id = L"moss",
        .name = L"Moss",
        .dark =
            {
                .windowBackground = Argb(0xFF0D1711),
                .surface = Argb(0xFF142219),
                .surfaceHover = Argb(0xFF203528),
                .textPrimary = Argb(0xFFE6EFE8),
                .textSecondary = Argb(0xFF9FB4A5),
                .selection = Argb(0xFF1E472E),
                .track = Argb(0xFF293F31),
                .previewPlate = Argb(0xFF3A5041),
                .accent = Argb(0xFF3FA66B),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x403FA66B),
                .cornerGlow = Argb(0x30C2D24B),
            },
        .light =
            {
                .windowBackground = Argb(0xFFE6EEE8),
                .surface = Argb(0xFFF6FAF7),
                .surfaceHover = Argb(0xFFD3E0D6),
                .textPrimary = Argb(0xFF16251B),
                .textSecondary = Argb(0xFF495F50),
                .selection = Argb(0xFFCDE7D5),
                .track = Argb(0xFFD3E0D6),
                .previewPlate = Argb(0xFFC3D2C7),
                .accent = Argb(0xFF198A51),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x383FA66B),
                .cornerGlow = Argb(0x33C2D24B),
            },
    },
    {
        .id = L"ember",
        .name = L"Ember",
        .dark =
            {
                .windowBackground = Argb(0xFF1C120D),
                .surface = Argb(0xFF281B14),
                .surfaceHover = Argb(0xFF3F2A21),
                .textPrimary = Argb(0xFFF4EAE5),
                .textSecondary = Argb(0xFFBFA89E),
                .selection = Argb(0xFF58321F),
                .track = Argb(0xFF4A3329),
                .previewPlate = Argb(0xFF5B443A),
                .accent = Argb(0xFFF2793A),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x40F2793A),
                .cornerGlow = Argb(0x30F0458B),
            },
        .light =
            {
                .windowBackground = Argb(0xFFF2E9E5),
                .surface = Argb(0xFFFCF8F6),
                .surfaceHover = Argb(0xFFE6D8D2),
                .textPrimary = Argb(0xFF2C1D16),
                .textSecondary = Argb(0xFF6A5349),
                .selection = Argb(0xFFF5D8CC),
                .track = Argb(0xFFE6D8D2),
                .previewPlate = Argb(0xFFD9CAC3),
                .accent = Argb(0xFFBB4F04),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x38F2793A),
                .cornerGlow = Argb(0x33F0458B),
            },
    },
    {
        .id = L"heather",
        .name = L"Heather",
        .dark =
            {
                .windowBackground = Argb(0xFF15121D),
                .surface = Argb(0xFF1F1B2B),
                .surfaceHover = Argb(0xFF322B43),
                .textPrimary = Argb(0xFFEDEAF5),
                .textSecondary = Argb(0xFFAFAAC3),
                .selection = Argb(0xFF41345F),
                .track = Argb(0xFF3B354E),
                .previewPlate = Argb(0xFF4C465F),
                .accent = Argb(0xFF9A6BF5),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x409A6BF5),
                .cornerGlow = Argb(0x30F062B8),
            },
        .light =
            {
                .windowBackground = Argb(0xFFECEAF3),
                .surface = Argb(0xFFF9F8FC),
                .surfaceHover = Argb(0xFFDDD9E9),
                .textPrimary = Argb(0xFF221E2F),
                .textSecondary = Argb(0xFF5B556E),
                .selection = Argb(0xFFE1DAF8),
                .track = Argb(0xFFDDD9E9),
                .previewPlate = Argb(0xFFCECADC),
                .accent = Argb(0xFF8251D9),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x389A6BF5),
                .cornerGlow = Argb(0x33F062B8),
            },
    },
    {
        .id = L"coral",
        .name = L"Coral",
        .dark =
            {
                .windowBackground = Argb(0xFF1C1112),
                .surface = Argb(0xFF29191B),
                .surfaceHover = Argb(0xFF40282A),
                .textPrimary = Argb(0xFFF5E9EA),
                .textSecondary = Argb(0xFFC1A6A8),
                .selection = Argb(0xFF5A2D33),
                .track = Argb(0xFF4B3134),
                .previewPlate = Argb(0xFF5D4245),
                .accent = Argb(0xFFF0627A),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x40F0627A),
                .cornerGlow = Argb(0x30FFA552),
            },
        .light =
            {
                .windowBackground = Argb(0xFFF3E8E9),
                .surface = Argb(0xFFFCF7F8),
                .surfaceHover = Argb(0xFFE8D7D8),
                .textPrimary = Argb(0xFF2D1C1D),
                .textSecondary = Argb(0xFF6C5153),
                .selection = Argb(0xFFF7D5D8),
                .track = Argb(0xFFE8D7D8),
                .previewPlate = Argb(0xFFDBC8C9),
                .accent = Argb(0xFFC53A57),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x38F0627A),
                .cornerGlow = Argb(0x33FFA552),
            },
    },
    {
        .id = L"graphite",
        .name = L"Graphite",
        .dark =
            {
                .windowBackground = Argb(0xFF121517),
                .surface = Argb(0xFF1B1E22),
                .surfaceHover = Argb(0xFF2B3036),
                .textPrimary = Argb(0xFFEAECEF),
                .textSecondary = Argb(0xFFA9AEB5),
                .selection = Argb(0xFF343E4A),
                .track = Argb(0xFF353A41),
                .previewPlate = Argb(0xFF464B51),
                .accent = Argb(0xFF7C8DA3),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x297C8DA3),
                .cornerGlow = Argb(0x1A7C8DA3),
            },
        .light =
            {
                .windowBackground = Argb(0xFFE9EBEE),
                .surface = Argb(0xFFF8F9FA),
                .surfaceHover = Argb(0xFFD9DCE0),
                .textPrimary = Argb(0xFF1E2126),
                .textSecondary = Argb(0xFF545A60),
                .selection = Argb(0xFFD9E0E8),
                .track = Argb(0xFFD9DCE0),
                .previewPlate = Argb(0xFFCACED2),
                .accent = Argb(0xFF65768B),
                .danger = Argb(0xFFC93A42),
                .onDanger = Argb(0xFFFFFFFF),
                .windowGlow = Argb(0x297C8DA3),
                .cornerGlow = Argb(0x1F7C8DA3),
            },
    },
};

} // namespace

std::span<const ColorStyle> ColorStyles() noexcept
{
    return Styles;
}

} // namespace skerry
