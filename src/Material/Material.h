// Material base class.
// Materials will be created by the Device from a MaterialSetup (? << we need something to hold engine data, ie. the DescriptorSet)
// Device will derive this class to store any additional data (?)
// Materials hold no State, just the uniform buffers and textures.
// i think for now i won't handle dynamic uniform data as it needs to be double (or more) buffered, 
// so i think we tend to end up with materials which are fixed, or have data set per frame (and no middle ground)
#pragma once
#include "stdafx.h"
#include "Material/MaterialSlot.h"
#include "State/RasteriserState.h"
#include "DebugUtil/Options/MeshOptions.h"
#include "Scene/SceneRenderPass.h" // or just use an int?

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

	bool						HasMaterialSlot(const int materialSlotID) const;
    bool                        GetUVChannelForMaterialSlotID(const int materialSlotID, unsigned int& uvChannel) const;

	/* LEGACY
    void                        SetMaterialSlotData(const MaterialSlotID slotID, const MaterialTextureSetup& textureSetup);
    const MaterialSlotData*     GetMaterialSlotData(const MaterialSlotID slotID) const { assert(slotID < num_MaterialSlotID); return m_materialSlotData[slotID].Get(); }*/

	/*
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
    void                        UpdateConstantBufferDataFromCache();*/

    const SceneRenderPass       GetSceneRenderPass() const;

	/* LEGACY: if this exists at all, it needs to be through Device interface, eg. Device::PushMaterial(Material*) and PopMaterial()
    void                        PreRender(Device* device);  // set states
    void                        PostRender(Device* device); // restore state
	*/

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    void                        AddRef();
    ULONG                       Release();

private:
    std::string                 m_name;
    ULONG                       m_refCount;
	SceneRenderPass				m_sceneRenderPass;

    //int							m_hasMaterialSlots;
    std::vector<int>            m_materialSlotToUVChannel;

    /*enum RasteriserOptions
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
    };*/

protected:
	/*
    static RasteriserState*     m_rasteriserStates[num_ROP][num_CullMode];
    static BlendState*          m_blendStates[num_Blend];

    MaterialSlotData            m_materialSlotData[num_MaterialSlotID];
    ConstantBuffer*             m_vertexConstantBuffer;
    ConstantBuffer*             m_pixelConstantBuffer;
    CullMode                    m_cullMode;
    int                         m_blendState;

    VertexConstantBufferData    m_vertexConstantBufferCache;
    PixelConstantBufferData     m_pixelConstantBufferCache;
	*/
};