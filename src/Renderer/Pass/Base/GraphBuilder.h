// move <the setup structs which GraphNode derived classes use> out of the main GraphNode class
// - this is more inkeeping with the ClassName.h & ClassNameSetup.h convention used elsewhere
// - a huge proportion of GraphNode.h was setup, which felt weird
// - slightly reduces the dependencies on GraphNode.h derived class header files
//   (though we now need this include in all GraphNode.cpp files)
// - hopefully this can ultimately become an actual setup class

#pragma once

#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"  // for MaterialUniformSlot_Effect
#include "RenderAPI/DeviceTypes.h"
#include "Renderer/Pass/Base/GraphNode.h" // for GraphNode::TemplateData (bit weird)

struct PipelineStateVariant;
struct GraphPass;
class Graph;
struct Attachment;

namespace GraphBuilder
{
    enum OutputType
    {
        Default,
        Depth,
        CPU,
        Present,
    };

    enum LoadOp // clunky dupe of RenderPass enum
    {
        LoadOp_DontCare,
        LoadOp_Clear,
        LoadOp_Load
    };

    enum StencilTest
    {
        StencilTest_None,
        StencilTest_IfSet,
        StencilTest_IfClear,
    };

    struct ShaderData : ShaderCodeSetup
    {
        ShaderData(ShaderType shaderType, const char* filename, GraphNode::UniformData* uniformData = nullptr, const char* defines = nullptr, const char* entryPoint = nullptr, const char* profile = nullptr)
            : ShaderCodeSetup(shaderType, filename, nullptr)
        {
            if (uniformData)
                m_uniformData.push_back(uniformData);

            if (defines)
                AddCommaDelimitedDefinesString(defines);

            if (entryPoint)
                m_entryPoint = entryPoint;

            if (profile)
                m_profile = profile;
        }
        ShaderData() : ShaderCodeSetup() {}

        const bool HasShader() const { return m_filename.size() != 0; }

        std::vector<GraphNode::UniformData*>   m_uniformData;  // both Frag only atm
        std::vector<GraphNode::StorageData*>   m_storageData;  // both Frag only atm
    };

    struct VertShaderData : ShaderData
    {
        VertShaderData(const char* filename, GraphNode::UniformData* uniformData = nullptr, const char* defines = nullptr, const char* entryPoint = nullptr, const char* profile = nullptr)
            : ShaderData(ShaderType_Vert, filename, uniformData, defines, entryPoint, profile)
        {
        }
    };

    struct FragShaderData : ShaderData
    {
        FragShaderData(const char* filename, GraphNode::UniformData* uniformData = nullptr, const char* defines = nullptr, const char* entryPoint = nullptr, const char* profile = nullptr)
            : ShaderData(ShaderType_Frag, filename, uniformData, defines, entryPoint, profile)
        {
        }
    };
}

// general design goals
// - more readable and modern render graph
// - explicit declaration of inputs (also avoiding 'create if doesn't exist')
//   as per the internals, we destinguish 1/ creation of resources 2/ referencing of resources (eg. subresources, certain Aspects)
// - less monolithic pass setup
// - 'create on the fly', rather than heavy queueing
// - where possible 
//   - use public data to reduce header size
//   - use mandatory params where we need to encourage caller to think about requirements
//   - make it possible to create majority of OutputRef/InputRef as temporaries
//
// PassSetup implementation
// - want to be able to create passes as we go, 
//   - means we fail early, ideally close to the cause
//   - looking up previous passes becomes consistent, as they're all added to the same place
// - however, to do that we need to know when we've finished initialising the Pass,
//   which either requires separate: create pass, add inputs/outputs, add pass
//   or we use a setup struct
// - although using PassSetups becamse monolithic before, hopefully we can improve on that

// being spineless, i'm leaving this code and #if-ing it out, despite the fact it doesn't make sense any more;
// - the old design was 'create on demand' and render targets were created as a result of outputs being added to a pass
// - now, we explicitly create our targets, then create passes entirely separately.
//   ie. sizes are a property of outputs, not passes
// - at least removing the interface for now, as it's silly
//#define ALLOW_GRAPH_BUILDER_2_SIZE

namespace GraphBuilder2
{
    enum class ResourceHandle { Invalid = -1 };
    //enum class PassHandle { Invald };

    class Builder;

    //
    // (this could move inside PassSetup, maybe with some ctors)
    //

    struct ViewData // an unpacked TextureViewData
    {
        static const uint32_t   AllMips = -1;
        static const uint32_t   AllLayers = -1;

        uint32_t                m_numMips = 1;
        uint32_t                m_baseMip = 0;
        uint32_t                m_numLayers = 1;
        uint32_t                m_baseLayer = 0;
    };

    //
    // PassSetup and derived classes
    // #WeirdCallback handles odd cases which don't seem that callbacky to me
    // - see GraphPass::Attach(): we're a callback pass, but have specified a shader
    //

    class PassSetup
    {
    public:
        PassSetup(const GraphNode::TemplateData& templateData)
        #ifdef ALLOW_GRAPH_BUILDER_2_SIZE
            : m_width(templateData.m_width)
            , m_height(templateData.m_height)
        #endif
        {
        }

        PassSetup(const Builder& builder);

        // outputs
        struct OutputRef
        {
            OutputRef(ResourceHandle hResource, GraphBuilder::LoadOp loadOp, BlendMode blendMode = BlendMode_None)
                : m_hResource(hResource)
                , m_loadOp(loadOp) // vulkanspeak: "DontCare" means you will write all pixels, ie. no need to clear or load
                , m_blendMode(blendMode)
            {
                assert(hResource != ResourceHandle::Invalid);
            }

            ResourceHandle              m_hResource;
            GraphBuilder::LoadOp        m_loadOp = GraphBuilder::LoadOp_DontCare;
            BlendMode                   m_blendMode;
            DeviceRenderTargetFormat    m_format = DeviceRenderTargetFormat_DefaultColourTarget;
            const glm::vec4*            m_clearColour = nullptr;
            ViewData                    m_viewData;
        };
        void AddOutput(OutputRef& output) { m_outputs.push_back(output); }

        // inputs
        enum class Aspect
        {
            Colour = 0x0001,
            Depth = 0x0002,
            Stencil = 0x0004,
        };
        struct InputRef
        {
            InputRef(const char* samplerName, ResourceHandle hResource, ShaderType shaderType, Aspect aspect = Aspect::Colour)
                : m_samplerName(samplerName)
                , m_hResource(hResource)
                , m_shaderType(shaderType)
                , m_aspect(aspect)
            {
            }

            const char* m_samplerName;
            ResourceHandle          m_hResource;
            ShaderType              m_shaderType;

            Aspect                  m_aspect;

            bool                    m_forceLinear = false;
            bool                    m_skipDescriptorWrite = false;
            TextureSamplerSetup*    m_samplerSetup = nullptr;

            ViewData                m_viewData;
        };
        void AddInput(const InputRef& input) { m_inputs.push_back(input); }

        // general pass properties
        #ifdef ALLOW_GRAPH_BUILDER_2_SIZE
        void SetSize(unsigned int width, unsigned int height) { m_width = width; m_height = height; }
        void ReduceSize(int scale) { m_width /= scale; m_height /= scale; }
        #endif

        bool                            m_isResult = false; // a PostProcess contains a number of PassSetups, only one will be the result (ie. input of next PostProcess). must be single output
        bool                            m_oneShot = false;
        unsigned int                    m_depth = 1;

        void SetDynamicVertexData(GraphNode::VertexData* vertexData) { assert(vertexData && vertexData->m_data); m_dynamicVertexData = vertexData; }
        void SetVertShader(const GraphBuilder::VertShaderData& shaderData) { m_shaderData[ShaderType_Vert] = shaderData; }
        void SetFragShader(const GraphBuilder::FragShaderData& shaderData) { m_shaderData[ShaderType_Frag] = shaderData; }
        GraphNode::Vertex*              m_constVertexData = nullptr;
        bool                            m_depthTest = true; // Pipeline: could roll these 4 into a DepthStencilStateSetup and just pass that in. would also remove StencilTest enum
        bool                            m_depthWrite = true;
        GraphBuilder::StencilTest       m_stencilTest = GraphBuilder::StencilTest_None;
        bool                            m_stencilClear = false;
        const PipelineStateVariant*     m_pipelineStateVariant = nullptr;
        bool*                           m_enabledFlagPtr = nullptr;
        int                             m_callbackID = -1;
        std::vector<MaterialSetup::CustomSamplerSetup> m_customSamplerSetups;

    private:
        #ifdef ALLOW_GRAPH_BUILDER_2_SIZE
        // all outputs share the same dimensions (Vulkan FrameBuffer rules)
        unsigned int                    m_width;
        unsigned int                    m_height;
        #endif

        // #WeirdCallback
        GraphNode::VertexData*          m_dynamicVertexData = nullptr;
        GraphBuilder::ShaderData        m_shaderData[num_ShaderType];

        friend class Builder;
        std::vector<OutputRef>          m_outputs;
        std::vector<InputRef>           m_inputs;
    };

    //
    // Builder
    //

    // GraphNode will be passed a Builder& and this struct
    struct BuilderParams
    {
        // global const
        #ifdef ALLOW_GRAPH_BUILDER_2_SIZE // m_templateData is basically redundant now, but it remains as a legacy way of getting the device dimensions in
        #endif
        GraphNode::TemplateData m_templateData;

        // global variables
        GraphPass*              m_sourcePass;
        GraphPass*              m_lastEnabledPass;

        // per-GraphNode state
        GraphNode*              m_callerNode;
        bool                    m_isNewNode;
        int                     m_numResultsAdded;
        GraphPass*              m_resultPass;
    };

    // Temporary mechanic to help phase things out (guess i could also have used -ve values in ResourceHandle enum)
    enum class StandardInputs
    {
        Source,
        LastEnabled,
        Depth,
    };

    // Builder class could be pure-virtual and implemented internally to hide some specifics
    // - likely this will be called by a Graph method and will call back to that
    class Builder
    {
    public:
        Builder(Graph* graph, BuilderParams& builderParams);
        const BuilderParams& GetParams() const { return m_builderParams; }

        // resources
        struct OutputScale // hopefully this should render PassSetup's templateData use redundant, as it's very weird (scale should be a property of the output, not the pass)
        {
            bool    m_fromBuilderParams = true;
            float   m_builderParamsDivisor = 1.0f;
            uint    m_sizeX = 0, m_sizeY = 0, m_sizeZ = 0;
        };
        ResourceHandle CreateColourOutput(const char* name, uint numMips, uint numLayers, DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget, const OutputScale* outputScale = nullptr);
        ResourceHandle CreateDepthOutput(const char* name, uint numMips, uint numLayers, const OutputScale* outputScale = nullptr);
        ResourceHandle CreateCPUOutput(const char* name, DeviceRenderTargetFormat format, const OutputScale* outputScale = nullptr);

        ResourceHandle FindResourceByName(const char* name);
        ResourceHandle FindResourceByEnum(StandardInputs standardInput);

        ResourceHandle CreateFileInput(const char* filename);
        ResourceHandle CreateFileArrayInput(const char** filenames, const size_t numNames);

        // passes
        void AddPass(const char* passName, const PassSetup& passSetup);

    private:
        // resources can be inputs or outputs, so we'll make a mega-struct for now
        enum class ResourceType
        {
            Attachment,
            QueuedFileInput,
        };
        struct ResourceData
        {
            ResourceData(ResourceType resourceType, std::string resourceName)
                : m_resourceType(resourceType)
                , m_resourceName(resourceName)
            {
            }

            ResourceType                m_resourceType;
            std::string                 m_resourceName;

            // Attachment: either created (immediately) through our CreateXOutput() methods, or through a FindResourceByName() call (note: latter uses contextual data, eg. last x)
            Attachment*                 m_attachment;

            // QueuedFileInput: created through CreateFileInput() methods (note: we haven't declared a struct for this, the resource won't be created until much later, in GraphPass::SetHashState(), anyway)
            std::vector<std::string>    m_inputFilenames;
        };
        std::vector<ResourceData> m_resources;

    private:
        Builder();

        ResourceHandle CreateGenericOutput(const char* name, DeviceRenderTargetFormat format, uint numMips, uint numLayers, const OutputScale* outputScale, GraphBuilder::OutputType outputType);
        ResourceHandle AddResource(const ResourceData& data);

        void CommonSetupOutputs(const PassSetup& inPassSetup, GraphBuilder::PassSetup& outPassSetup);
        void Common_CreatePasss(const GraphBuilder::PassSetup& outPassSetup);

        void ViewDataToTexutreViewData(const ViewData& inViewData, uint8_t& mipIndex, uint8_t& layerIndex) const;

    private:
        Graph* m_graph;
        BuilderParams& m_builderParams;
    };
}
