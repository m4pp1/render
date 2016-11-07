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

    void SetMaterialSlotData(const MaterialSlotID slotID, const TextureSetup& textureSetup);
    const MaterialSlotData* GetMaterialSlotData(const MaterialSlotID slotID) const { assert(slotID < num_MaterialSlotID); return m_materialSlotData[slotID].Get(); }

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    ULONG m_refCount;

protected:
    MaterialSlotData m_materialSlotData[num_MaterialSlotID];

    float m_oneOverHeightMapW;
    float m_oneOverHeightMapH;

    float m_reflectivity;

    DirectX::XMFLOAT4 m_ambientColour;

    bool m_hasDiffuseColour;
    DirectX::XMFLOAT4 m_diffuseColour;

    bool m_hasSpecularColour;
    DirectX::XMFLOAT4 m_specularColour;

    RasteriserState* m_rasteriserState;
};