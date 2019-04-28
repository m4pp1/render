// Material base class.
// Materials are created by the Device from a MaterialSetup, which may set defines in response to loaded textures,
// and then provides a MaterialSlots for our (and derived) ctors.
// Materials hold little State, just the uniform buffers and textures, you still need a PipelineState to ref this data.
//
// derived classes handle dynamic uniform data, but current vulkan impl means it can only be changed once per frame
// (ie. material, not material instance), this is less flexible but has the advantage that currently
// we can avoid copying a lot of data to a buffer every frame
#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"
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

    const SceneRenderPass       GetSceneRenderPass() const { return m_sceneRenderPass; }

protected:
    Material(const MaterialSetup& setup, const MaterialSlots& materialSlots);
    virtual ~Material();

    MaterialSlots               m_materialSlots;
    ShaderDefineVector          m_defines[num_ShaderType];      // retained purely for PipelineState

    void                        AddRef();
    ULONG                       Release();

private:
    std::string                 m_name;
    ULONG                       m_refCount;
    SceneRenderPass             m_sceneRenderPass;
};