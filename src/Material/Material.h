#pragma once
#include "stdafx.h"
#include "Material/MaterialSlot.h"

struct MaterialSetup;
class RasteriserState;

class Material
{
public:
    friend class MaterialManager;
    friend class Device;
    friend class Mesh;

    const std::string& GetName() { return m_name; }

    const bool HasDiffuseColour() const  { return m_hasDiffuseColour; }
    const bool HasSpecularColour() const { return m_hasSpecularColour; }

    const MaterialSlot* GetDiffuseTexture() const { return m_diffuse.Get(); }
    const MaterialSlot* GetNormalTexture() const { return m_normal.Get(); }
    const MaterialSlot* GetSpecularTexture() const { return m_specular.Get(); }
    const MaterialSlot* GetHeightTexture() const  { return m_height.Get(); }
    const MaterialSlot* GetReflectTexture() const { return m_reflect.Get(); }

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    ULONG m_refCount;

protected:
    MaterialSlot m_diffuse;
    MaterialSlot m_normal;
    MaterialSlot m_specular;

    MaterialSlot m_height;
    float m_oneOverHeightMapW;
    float m_oneOverHeightMapH;

    MaterialSlot m_reflect;
    float m_reflectivity;

    DirectX::XMFLOAT4 m_ambientColour;

    bool m_hasDiffuseColour;
    DirectX::XMFLOAT4 m_diffuseColour;

    bool m_hasSpecularColour;
    DirectX::XMFLOAT4 m_specularColour;

    RasteriserState* m_rasteriserState;
};