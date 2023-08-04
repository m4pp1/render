// internal class for PassChain

#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Shader/ShaderType.h"
#include "RenderAPI/Base/Texture/TextureLayout.h"
#include "RenderAPI/Base/Texture/TextureView.h"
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
        , m_type(GraphNode::OutputType::Default)
        , m_renderTargetFormat(DeviceRenderTargetFormat_BackBufferCompatible)
        , m_width(0)
        , m_height(0)
        , m_depth(1)
        , m_numMips(1)
        , m_numLayers(1)
        , m_stagingTexture(nullptr)
        , m_outputTexture(nullptr)
    {
    }

    // data assigned during setup
    std::string                 m_name;
    GraphNode::OutputType       m_type;
    DeviceRenderTargetFormat    m_renderTargetFormat;

    const bool                  IsDepth() const { return m_type == GraphNode::OutputType::Depth; }
    const bool                  IsPresent() const { return m_type == GraphNode::OutputType::Present; }

    // attachment data
    int                         m_width;
    int                         m_height;
    int                         m_depth;
    int                         m_numMips;
    int                         m_numLayers;
    Texture*                    m_stagingTexture;
    Texture*                    m_outputTexture; // vulkan Texture may contain multiple Images
};

struct AttachmentRef
{
    static const int Flag_IsFirstReference  = 0x01;
    static const int Flag_IsResult          = 0x02;
    static const int Flag_CanBindAsInput    = 0x04;
    static const int Flag_ReadStencil       = 0x08;
    static const int Flag_ReadsAttachmentSource = 0x10;
    static const int Flag_ReadsLastEnabledPass  = 0x20;
    static const int Flag_IsTempInput           = 0x40; // remove from m_tempInputs[] each frame, don't add to Material
    static const int Flag_IsTempAttachment      = 0x80; // search in m_tempAttachments, final transition is to read
    static const int Flag_SkipDescriptorWrite  = 0x100;

    AttachmentRef()
        : m_attachment(nullptr)
        , m_samplerName(nullptr)
        , m_flags(0)
        , m_blendMode(BlendMode_None)
        , m_needLayout(num_TextureLayout)
        , m_nextLayout(num_TextureLayout)
    {
    }

    Attachment*                 m_attachment;
    const char*                 m_samplerName;  // names are hardcoded, so c string should suffice
    TextureViewData             m_viewData;
    int                         m_flags;
    TextureSamplerSetup         m_samplerSetup;
    BlendMode                   m_blendMode;
    TextureLayout               m_needLayout;
    TextureLayout               m_nextLayout;
    GraphNode::LoadOp           m_loadOp;
    glm::vec4                   m_clearColour;
};

struct FileInput
{
    const char*                 m_samplerName;  // names are hardcoded, so c string should suffice
    std::vector<std::string>    m_filenames;
    bool                        m_forceLinear;
    TextureSamplerSetup         m_samplerSetup;
};

struct GraphPass
{
    static const int Flag_IsNewEffect       = 0x01;
    static const int Flag_IsResult          = 0x02;
    static const int Flag_IsCallbackPass    = 0x04; // atm: as main pass, but will ultimately mean, needs Render() callback probably has CBs
    static const int Flag_OneShot           = 0x08;
    static const int Flag_UseRenderPass     = 0x10;
    static const int Flag_DepthTest         = 0x20;
    static const int Flag_DepthWrite        = 0x40;
    static const int Flag_StencilClear      = 0x80;

    GraphPass(const GraphNode::SubPassSetup& passSetup);

    // data assigned during setup
    std::string                 m_name;

    static const size_t         MaxAttachmentRefs = 16;
    AttachmentRef               m_attachmentRefs[MaxAttachmentRefs];
    size_t                      m_numAttachmentRefs;
    size_t                      m_numAttachmentRefsIncludingTemps;

    std::vector<AttachmentRef*> m_passInputs;
    std::vector<FileInput>      m_fileInputs[num_ShaderType];
    std::vector<AttachmentRef*> m_outputs;
    std::vector<MaterialSetup::CustomSamplerSetup> m_customSamplerSetups;
    int                         m_flags;
    GraphNode::StencilTest      m_stencilTest;

    GraphNode::Vertex*          m_constVertexData;
    GraphNode::VertexData*      m_dynamicVertexData;
    GraphNode::ShaderData       m_shaderData[num_ShaderType];

    GraphNode*                  m_ownerPass; // TODO: rename me
    int                         m_callbackID;
    const PipelineStateVariant* m_pipelineStateVariant;

    // attachment interface
    void                        Attach(Device* device);
    void                        Detach(Device* device);

    uint32_t                    CalculateStateHash() const;
    void                        SetStateHash(Device* device, const uint32_t stateHash);

    void                        UpdateBuffers(Device* device);
    void                        ClearDirtyFlags();

    void                        Begin(Device* device);
    void                        Render(Device* device);
    void                        End(Device* device);

    // attachment data
    VertexBuffer*               m_vertexBuffer;
    PipelineState*              m_pipeline;

    // dynamic data
    struct DynamicData
    {
        Pass*                   m_renderPass; // TODO: m_pass
        Material*               m_material;
    };

    typedef std::map<uint32_t, DynamicData> HashToDynamicData;
    typedef std::pair<uint32_t, DynamicData> HashToDynamicDataPair;

    bool                        m_isEnabled;
    bool*                       m_externalEnabledFlagPtr;
    int                         m_renderCount;
    uint32_t                    m_stateHash;
    HashToDynamicData           m_dynamicDataMap;
    DynamicData*                m_currDynamicData;
};