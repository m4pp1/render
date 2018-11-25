#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Base/Pass/PostProcess.h"
#include "RenderAPI/Base/State/BlendState.h"

class Device;
class SwapChain;
class VertexBuffer;
class PipelineState;
class Material;
class Texture;

// implicitly first used as an output
// but it's confusing to name it Target as is later used as an input
struct Attachment
{
    Attachment(const char* name)
        : m_name(name)
        , m_isPresent(false)
        , m_width(0)
        , m_height(0)
    {
    }

    // data assigned during setup
    std::string                 m_name;
    bool                        m_isPresent;

    // attachment data
    int                         m_width;
    int                         m_height;
    std::vector<Texture*>       m_textures; // TODO_MERGE_RENDER_TARGET_SWAP_CHAIN: refactor this so VulkanTexture has multiple images when it's a render target
};

struct AttachmentRef
{
    static const int Flag_IsFirstReference  = 0x01;
    static const int Flag_IsResult          = 0x02;
    static const int Flag_TransitionToWrite = 0x04;
    static const int Flag_CanBindAsInput    = 0x08;

    AttachmentRef(Attachment* attachment)
        : m_attachment(attachment)
        , m_flags(0)
    {
    }

    Attachment*                 m_attachment;
    int                         m_flags;
};

struct Pass
{
    static const int Flag_IsNewEffect       = 0x01;
    static const int Flag_IsPresent         = 0x02;
    static const int Flag_IsResult          = 0x04;
    static const int Flag_IsMainPass        = 0x08; // main pass doesn't need vertex buffer etc

    Pass(const PostProcess::PassSetup& passSetup);

    // data assigned during setup
    std::string                 m_name;

    std::vector<AttachmentRef>  m_inputs;
    std::vector<AttachmentRef>  m_outputs;
    Texture*                    m_depthStencil;
    int                         m_flags;

    const char*                 m_vertShaderName;
    const char*                 m_fragShaderName;
    PostProcess::UniformData*   m_vertUniformData;
    PostProcess::UniformData*   m_fragUniformData;
    BlendMode                   m_blendMode; // TODO_SPLIT_BLEND_MODE: strictly this should be per-output

    // attachment interface
    void                        Attach(Device* device, const SwapChain& swapChain);
    void                        Detach();

    void                        UpdateUniformBuffers();

    void                        Begin(Device* device);
    void                        Render(Device* device, const size_t swapIndex);
    void                        End(Device* device);

    // attachment data
    VertexBuffer*               m_vertexBuffer;
    PipelineState*              m_pipeline;
    VulkanRenderPass*           m_renderPass;
    std::vector<Material*>      m_materials;
};

#if 0
struct BuiltPassData
{
    BuiltPassData(const PostProcess::PassData& passData, const char* passName);

    void Attach(Device* device, const SwapChain& swapChain, VulkanRenderPass* forcedOutputPass, const bool isFinal);
    void Detach();

    void UpdateUniformBuffers();
    void Render(Device* device, const size_t swapIndex);

    PostProcess::PassData           m_passData;
    int                             m_postProcessIndex;

    char                            m_passName[256];
    const char*                     m_targetName;
    VertexBuffer*                   m_vertexBuffer;
    PipelineState*                  m_pipeline;
    PostProcess::UniformData*       m_vertUniformData;
    PostProcess::UniformData*       m_fragUniformData;
    VulkanRenderPass*               m_renderPass;
    std::vector<VulkanRenderPass*>  m_renderPassInputs;
    std::vector<Material*>          m_materials;
};
#endif