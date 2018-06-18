#pragma once
#include "stdafx.h"
#include "Material/MaterialSlot.h"
#include "State/RasteriserState.h"
#include "DebugUtil/Options/MeshOptions.h"

struct MaterialSetup;
class RasteriserState;
class BlendState;
class ConstantBuffer;
enum SceneRenderPass;

class Material
{
public:
    friend class MaterialManager;
    friend class Device;
    friend class Mesh;

    static void                 StaticInit(Device* device);
    static void                 StaticDone();

    const std::string&          GetName() const { return m_name; }

    void                        SetMaterialSlotData(const MaterialSlotID slotID, const MaterialTextureSetup& textureSetup);
    const MaterialSlotData*     GetMaterialSlotData(const MaterialSlotID slotID) const { assert(slotID < num_MaterialSlotID); return m_materialSlotData[slotID].Get(); }

    // see cbPerObjectMaterial in SimpleVertex.hlsl
    struct VertexConstantBufferData
    {
        DirectX::XMVECTOR       m_oneOverHeightMapSize;
    };

    // see cbPerObjectMaterial in SimplePixel.hlsl
    struct PixelConstantBufferData
    {
        DirectX::XMFLOAT4       m_matAmbientColour;
        DirectX::XMFLOAT4       m_matDiffuseColour; // tbh, weird to have this in the pixel shader. this is just per the stolen original
        DirectX::XMFLOAT4       m_matSpecularColourShininess; // .rgb = colour, .a = shininess
        float                   m_reflectivity;
        float                   m_detailPower;
        float                   m_detailRange;
        float                   m_pad;
        float                   m_detailTile0[2];
        float                   m_detailTile1[2];
        float                   m_detailTile2[2];
    };

    VertexConstantBufferData*   GetVertexConstantBufferCache() { return &m_vertexConstantBufferCache; }
    PixelConstantBufferData*    GetPixelConstantBufferCache() { return &m_pixelConstantBufferCache; }
    void                        UpdateConstantBufferDataFromCache();

    const SceneRenderPass       GetSceneRenderPass() const;

    void                        PreRender(Device* device);  // set states
    void                        PostRender(Device* device); // restore state

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    void                        AddRef();
    ULONG                       Release();

private:
    std::string                 m_name;
    ULONG                       m_refCount;

    enum RasteriserOptions
    {
        ROP_Default,
        #ifdef MATERIAL_CREATE_DEBUG_ROP
        ROP_Debug,
        #endif

        num_ROP
    };

    enum BlendStates
    {
        Blend_Default,
        Blend_Alpha,

        num_Blend
    };

protected:
    static RasteriserState*     m_rasteriserStates[num_ROP][num_CullMode];
    static BlendState*          m_blendStates[num_Blend];

    MaterialSlotData            m_materialSlotData[num_MaterialSlotID];
    ConstantBuffer*             m_vertexConstantBuffer;
    ConstantBuffer*             m_pixelConstantBuffer;
    CullMode                    m_cullMode;
    int                         m_blendState;

    VertexConstantBufferData    m_vertexConstantBufferCache;
    PixelConstantBufferData     m_pixelConstantBufferCache;
};