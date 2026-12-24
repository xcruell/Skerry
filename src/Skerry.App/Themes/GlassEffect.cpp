#include "pch.h"
#include "Themes/GlassEffect.h"

#include <d2d1_1.h>
#include <d2d1effects.h>
#include <windows.graphics.effects.interop.h>
#include <winrt/Windows.Foundation.h>

namespace skerry
{

using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Graphics::Effects;

namespace
{

// One of the effects that are built into Direct2D, with its properties in the order of Direct2D.
struct BuiltInEffect : winrt::implements<BuiltInEffect, IGraphicsEffect, IGraphicsEffectSource,
                                         ABI::Windows::Graphics::Effects::IGraphicsEffectD2D1Interop>
{
    BuiltInEffect(const GUID& id, std::vector<IPropertyValue> properties, IGraphicsEffectSource source)
        : m_id{id}, m_properties{std::move(properties)}, m_source{std::move(source)}
    {
    }

    winrt::hstring Name() const
    {
        return m_name;
    }
    void Name(winrt::hstring const& name)
    {
        m_name = name;
    }

    IFACEMETHODIMP GetEffectId(GUID* id) noexcept override
    {
        RETURN_HR_IF_NULL(E_POINTER, id);
        *id = m_id;
        return S_OK;
    }

    // Only needed to change properties of a finished effect.
    IFACEMETHODIMP GetNamedPropertyMapping(
        LPCWSTR, UINT*, ABI::Windows::Graphics::Effects::GRAPHICS_EFFECT_PROPERTY_MAPPING*) noexcept override
    {
        return E_NOTIMPL;
    }

    IFACEMETHODIMP GetPropertyCount(UINT* count) noexcept override
    {
        RETURN_HR_IF_NULL(E_POINTER, count);
        *count = static_cast<UINT>(m_properties.size());
        return S_OK;
    }

    IFACEMETHODIMP GetProperty(UINT index, ABI::Windows::Foundation::IPropertyValue** value) noexcept override
    {
        RETURN_HR_IF_NULL(E_POINTER, value);
        RETURN_HR_IF(E_BOUNDS, index >= m_properties.size());
        winrt::copy_to_abi(m_properties[index], *reinterpret_cast<void**>(value));
        return S_OK;
    }

    IFACEMETHODIMP GetSource(
        UINT index, ABI::Windows::Graphics::Effects::IGraphicsEffectSource** source) noexcept override
    {
        RETURN_HR_IF_NULL(E_POINTER, source);
        RETURN_HR_IF(E_BOUNDS, index != 0);
        winrt::copy_to_abi(m_source, *reinterpret_cast<void**>(source));
        return S_OK;
    }

    IFACEMETHODIMP GetSourceCount(UINT* count) noexcept override
    {
        RETURN_HR_IF_NULL(E_POINTER, count);
        *count = 1;
        return S_OK;
    }

private:
    GUID m_id;
    std::vector<IPropertyValue> m_properties;
    IGraphicsEffectSource m_source;
    winrt::hstring m_name;
};

template <typename... Values> std::vector<IPropertyValue> CreateProperties(Values... values)
{
    return {values.template as<IPropertyValue>()...};
}

} // namespace

IGraphicsEffect CreateGlassEffect(const GlassMaterial& glass, IGraphicsEffectSource const& source)
{
    IGraphicsEffectSource blurred = source;
    if (glass.blur > 0)
    {
        blurred = winrt::make<BuiltInEffect>(
            CLSID_D2D1GaussianBlur,
            CreateProperties(PropertyValue::CreateSingle(glass.blur),
                             PropertyValue::CreateUInt32(D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED),
                             // Otherwise the edges would fade out.
                             PropertyValue::CreateUInt32(D2D1_BORDER_MODE_HARD)),
            source);
    }

    // Colors arrive multiplied with their alpha, as the matrix expects it.
    return winrt::make<BuiltInEffect>(
        CLSID_D2D1ColorMatrix,
        CreateProperties(PropertyValue::CreateSingleArray(GlassMatrix(glass)),
                         PropertyValue::CreateUInt32(D2D1_COLORMATRIX_ALPHA_MODE_STRAIGHT),
                         PropertyValue::CreateBoolean(true)),
        blurred);
}

} // namespace skerry
