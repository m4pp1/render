// Material base class.
// Materials are created by the Device from a MaterialSetup.
// Derived classes fill m_textureSlots[] and store any device additional data.
// Materials hold little State, just the uniform buffers and textures, you still need a PipelineState to ref this data.
// i think for now i won't handle dynamic uniform data as it needs to be double (or more) buffered, 
// so i think we tend to end up with materials which are fixed, or have data set per frame (and no middle ground)
// ie. the derived vulkan implementation can't currently support material instances, but has the advantage that currently
// we can avoid copying a lot of data to a buffer every frame
#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Core/DebugUtil/Options/MeshOptions.h"
#include "RenderAPI/Base/Shader/ShaderType.h"
#include "Renderer/Scene/SceneRenderPass.h" // DEP_TODO: or just use an int? also this includes Renderer/ - abstraction fail!

struct MaterialSetup;
struct MaterialTextureSetup;
class RasteriserState;
class BlendState;
class ConstantBuffer;
enum SceneRenderPass;
class Texture;
class TextureSampler;

struct ShaderDefine;
typedef std::vector<ShaderDefine> ShaderDefineVector;

class Material
{
public:
    friend class MaterialManager;
    friend class Device;
    friend class Mesh;

    const std::string&          GetName() const { return m_name; }

    bool                        HasMaterialSlot(ShaderType shaderType, const int materialSlotID) const;
    bool                        GetUVChannelForMaterialSlotID(ShaderType shaderType, const int materialSlotID, unsigned int& uvChannel) const;
    Texture*                    GetTexture(ShaderType shaderType, const int materialSlotID);
    const ShaderDefineVector&   GetDefines(ShaderType shaderType) const { assert(shaderType < num_ShaderType); return m_defines[shaderType]; }

    // no uniform buffer access provided here, use Device::Map(Material*, ...) and Unmap() instead
    // note the derived GenericMaterial provides a standard-ish set of default material properties

    const SceneRenderPass       GetSceneRenderPass() const;

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    struct TextureSlot
    {
        TextureSlot()
            : m_texture(nullptr)
            , m_sampler(nullptr)
            , m_uvChannel(-1)
        {
        }

        void                    Init(const MaterialTextureSetup& setup);
        void                    Done();

        Texture*                m_texture;
        TextureSampler*         m_sampler;
        unsigned int            m_uvChannel;                    // retained purely for PipelineState (for shader defines)
    };
    std::vector<TextureSlot>    m_textureSlots[num_ShaderType];
    ShaderDefineVector          m_defines[num_ShaderType];      // retained purely for PipelineState

    void                        AddRef();
    ULONG                       Release();

private:
    std::string                 m_name;
    ULONG                       m_refCount;
    SceneRenderPass             m_sceneRenderPass;
};