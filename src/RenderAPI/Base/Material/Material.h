// Material base class.
// Materials will be created by the Device from a MaterialSetup (? << we need something to hold engine data, ie. the DescriptorSet)
// Device will derive this class to store any additional data (?)
// Materials hold no State, just the uniform buffers and textures.
// i think for now i won't handle dynamic uniform data as it needs to be double (or more) buffered, 
// so i think we tend to end up with materials which are fixed, or have data set per frame (and no middle ground)
#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Core/DebugUtil/Options/MeshOptions.h"
#include "RenderAPI/Base/Shader/ShaderType.h"
#include "Renderer/Scene/SceneRenderPass.h" // DEP_TODO: or just use an int?

struct MaterialSetup;
struct MaterialTextureSetup;
class RasteriserState;
class BlendState;
class ConstantBuffer;
enum SceneRenderPass;
class Texture;

class Material
{
public:
    friend class MaterialManager;
    friend class Device;
    friend class Mesh;

    static void                 StaticInit(Device* device);
    static void                 StaticDone();

    const std::string&          GetName() const { return m_name; }

    bool						HasMaterialSlot(ShaderType shaderType, const int materialSlotID) const;
    bool                        GetUVChannelForMaterialSlotID(ShaderType shaderType, const int materialSlotID, unsigned int& uvChannel) const;
    Texture*                    GetTexture(ShaderType shaderType, const int materialSlotID);

    /*
    // see cbPerObjectMaterial in SimpleVertex.hlsl
    struct VertexConstantBufferData
    {
        DirectX::XMVECTOR       m_oneOverHeightMapSize;
    };

    VertexConstantBufferData*   GetVertexConstantBufferCache() { return &m_vertexConstantBufferCache; }
    PixelConstantBufferData*    GetPixelConstantBufferCache() { return &m_pixelConstantBufferCache; }
    void                        UpdateConstantBufferDataFromCache();*/

    const SceneRenderPass       GetSceneRenderPass() const;

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    struct ResolvedTexture
    {
        ResolvedTexture() : m_texture(nullptr), m_textureSetup(nullptr) {}

        const MaterialTextureSetup*     m_textureSetup;
        Texture*                        m_texture;
    };

    void                        SetTextures(MaterialSetup& materialSetup, const std::vector<ResolvedTexture>* resolvedShaderTextures);

    void                        AddRef();
    ULONG                       Release();

private:
    std::string                 m_name;
    ULONG                       m_refCount;
    SceneRenderPass				m_sceneRenderPass;

    struct TextureSlot
    {
        TextureSlot()
            : m_texture(NULL)
            , m_uvChannel(-1)
        {
        }

        Texture*                m_texture;
        unsigned int            m_uvChannel;
    };
    std::vector<TextureSlot>    m_textureSlots[num_ShaderType];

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

    int                         m_blendState;
    */
};