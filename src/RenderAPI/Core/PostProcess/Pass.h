#include "stdafx.h"
#include "RenderAPI/Core/PostProcess/PostProcess.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Shader/ShaderType.h"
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
        , m_isPresent(false)
        , m_isDepthStencil(false)
        , m_width(0)
        , m_height(0)
        , m_renderTargetFormat(DeviceRenderTargetFormat_BackBufferCompatible)
    {
    }

    // data assigned during setup
    std::string                 m_name;
    bool                        m_isPresent;        // TODO: consider rolling into enum
    bool                        m_isDepthStencil;   // "
    DeviceRenderTargetFormat    m_renderTargetFormat;

    // attachment data
    int                         m_width;
    int                         m_height;
    Texture*                    m_texture; // vulkan Texture may contain multiple Images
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
        , m_blendMode(BlendMode_None)
    {
    }

    Attachment*                 m_attachment;
    int                         m_flags;
    BlendMode                   m_blendMode;
};

struct Pass
{
    static const int Flag_IsNewEffect       = 0x01;
    //static const int Flag_IsPresent         = 0x02;
    static const int Flag_IsResult          = 0x04;
    static const int Flag_IsMainPass        = 0x08; // main pass doesn't need vertex buffer etc
    static const int Flag_IsCallbackPass    = 0x10; // atm: as main pass, but will ultimately mean, needs Render() callback probably has CBs
    //static const int Flag_WritesAllPixels   = 0x20;
    static const int Flag_OneShot           = 0x40;

    Pass(const PostProcess::PassSetup& passSetup);

    // data assigned during setup
    std::string                 m_name;

    std::vector<AttachmentRef>  m_inputs;
    std::vector<AttachmentRef>  m_outputs;
    //Texture*                    m_depthStencil;
    int                         m_flags;
    PostProcess::LoadOp         m_outputLoadOp;

    const char*                 m_vertShaderName;
    const char*                 m_fragShaderName;
    PostProcess::Vertex*        m_vertexData;
    PostProcess::UniformData*   m_vertUniformData;
    PostProcess::UniformData*   m_fragUniformData;
    std::string                 m_vertShaderDefines;
    std::string                 m_fragShaderDefines;

    PostProcess*                m_postProcess;
    int                         m_postProcessPassID;
    const PipelineStateVariant* m_pipelineStateVariant;

    // attachment interface
    void                        Attach(Device* device);
    void                        Detach();

    void                        UpdateUniformBuffers(Device* device);
    void                        UpdateUniformBuffer(Device* device, ShaderType shaderType, PostProcess::UniformData* uniformData);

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