#pragma once

#include "GlassBrush.g.h"

#include "Themes/GlassMaterial.h"

namespace winrt::Skerry::implementation
{

struct GlassBrush : GlassBrushT<GlassBrush>
{
    GlassBrush() = default;

    // A tint that is completely opaque makes it a plain color.
    void Show(const skerry::GlassMaterial& glass);

    void OnConnected();
    void OnDisconnected();

private:
    void CreateBrush();

    skerry::GlassMaterial m_glass;
    bool m_isConnected{};
};

} // namespace winrt::Skerry::implementation

namespace winrt::Skerry::factory_implementation
{

struct GlassBrush : GlassBrushT<GlassBrush, implementation::GlassBrush>
{
};

} // namespace winrt::Skerry::factory_implementation
