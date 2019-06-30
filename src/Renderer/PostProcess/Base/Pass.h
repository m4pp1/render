// internal class for PassChain

#include "stdafx.h"
#include "Renderer/PostProcess/Base/PostProcess.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Shader/ShaderType.h"
#include "RenderAPI/Base/Texture/TextureLayout.h"
#include "RenderAPI/DeviceTypes.h"

class Device;
class SwapChain;
class VertexBuffer;
class PipelineState;
class Material;
class Texture;
class RenderPass;

// implicitly first used as an output
// but it's confusing to name it Target as is later used as an input
struct Attachment
{
    Attachment(const char* name)
        : m_name(name)
        , m_type(PostProcess::OutputType::Default)
        , m_renderTargetFormat(DeviceRenderTargetFormat_BackBufferCompatible)
        , m_width(0)
        , m_height(0)
        , m_depth(1)
        , m_stagingTexture(nullptr)
        , m_outputTexture(nullptr)
    {
    }

    // data assigned during setup
    std::string                 m_name;
    PostProcess::OutputType     m_type;
    DeviceRenderTargetFormat    m_renderTargetFormat;

    const bool                  IsDepth() const { return m_type == PostProcess::OutputType::Depth; }
    const bool                  IsPresent() const { return m_type == PostProcess::OutputType::Present; }

    // attachment data
    int                         m_width;
    int                         m_height;
    int                         m_depth;
    Texture*                    m_stagingTexture;
    Texture*                    m_outputTexture; // vulkan Texture may contain multiple Images
};

struct AttachmentRef
{
    static const int Flag_IsFirstReference  = 0x01;
    static const int Flag_IsResult          = 0x02;
    static const int Flag_CanBindAsInput    = 0x04;

    AttachmentRef(Attachment* attachment)
        : m_samplerName(nullptr)
        , m_attachment(attachment)
        , m_flags(0)
        , m_blendMode(BlendMode_None)
        , m_needLayout(num_TextureLayout)
        , m_nextLayout(num_TextureLayout)
    {
    }

    const char*                 m_samplerName;  // names are hardcoded, so c string should suffice
    Attachment*                 m_attachment;
    int                         m_flags;
    BlendMode                   m_blendMode;
    TextureLayout               m_needLayout;
    TextureLayout               m_nextLayout;
};

struct FileInput
{
    std::string                 m_filename;
    bool                        m_forceLinear;
};

struct Pass
{
    static const int Flag_IsNewEffect       = 0x01;
    static const int Flag_IsResult          = 0x02;
    static const int Flag_IsCallbackPass    = 0x04; // atm: as main pass, but will ultimately mean, needs Render() callback probably has CBs
    static const int Flag_OneShot           = 0x08;
    static const int Flag_UseRenderPass     = 0x10;

    Pass(const PostProcess::PassSetup& passSetup);

    // data assigned during setup
    std::string                 m_name;

    std::vector<AttachmentRef>  m_passInputs;
    std::vector<FileInput>      m_fileInputs[num_ShaderType];
    std::vector<AttachmentRef>  m_outputs;
    int                         m_flags;
    PostProcess::LoadOp         m_outputLoadOp;

    PostProcess::Vertex*        m_vertexData;
    PostProcess::ShaderData     m_shaderData[num_ShaderType];

    PostProcess*                m_postProcess;
    int                         m_postProcessPassID;
    const PipelineStateVariant* m_pipelineStateVariant;

    // attachment interface
    void                        Attach(Device* device);
    void                        Detach();

    void                        UpdateUniformBuffers(Device* device);
    void                        UpdateUniformBuffer(Device* device, ShaderType shaderType, PostProcess::UniformData* uniformData);
    void                        ClearUniformBufferDirtyFlags();

    void                        Begin(Device* device);
    void                        Render(Device* device);
    void                        End(Device* device);

    // attachment data
    VertexBuffer*               m_vertexBuffer;
    PipelineState*              m_pipeline;
    RenderPass*                 m_renderPass;
    Material*                   m_material;
    int                         m_renderCount;
};