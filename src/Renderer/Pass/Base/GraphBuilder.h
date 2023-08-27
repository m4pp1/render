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

    // keep this for now, but mainly to reduce changes to Graph and GraphPass
    struct PassSetup
    {
    private:
        struct OutputRef;
    public:
        friend GraphPass;
        friend Graph;

        static constexpr const char* AttachmentNameSource = "source";
        static constexpr const char* AttachmentNameLastEnabled = "lastEnabled";
        static constexpr const char* AttachmentNameDepth = "depth";

        // probably a helper ctor is more useful
        PassSetup(const GraphNode::TemplateData& templateData, const char* name)
            : m_name(name)
            , m_renderCallbackID(-1)
            , m_constVertexData(nullptr)
            , m_dynamicVertexData(nullptr)
            , m_isResult(false)
            , m_oneShot(false)
            , m_width(templateData.m_width)
            , m_height(templateData.m_height)
            , m_depth(1)
            , m_depthTest(true)
            , m_depthWrite(true)
            , m_stencilClear(false)
            , m_stencilTest(StencilTest_None)
            , m_pipelineStateVariant(nullptr)
            , m_enabledFlagPtr(nullptr)
        {
        }

        void AddVertFileInput(const char* samplerName, const char* name, const bool forceLinear = false, const TextureSamplerSetup* samplerSetup = nullptr) { m_inputs[ShaderType_Vert].push_back(InputRef(InputRef::File, samplerName, InputRef::Colour, &name, 1, forceLinear, samplerSetup)); }
        void AddFragFileInput(const char* samplerName, const char* name, const bool forceLinear = false, const TextureSamplerSetup* samplerSetup = nullptr) { m_inputs[ShaderType_Frag].push_back(InputRef(InputRef::File, samplerName, InputRef::Colour, &name, 1, forceLinear, samplerSetup)); }
        void AddVertFileArrayInput(const char* samplerName, const char** names, const size_t numNames, const bool forceLinear = false, const TextureSamplerSetup* samplerSetup = nullptr) { m_inputs[ShaderType_Vert].push_back(InputRef(InputRef::File, samplerName, InputRef::Colour, names, numNames, forceLinear, samplerSetup)); }
        void AddFragFileArrayInput(const char* samplerName, const char** names, const size_t numNames, const bool forceLinear = false, const TextureSamplerSetup* samplerSetup = nullptr) { m_inputs[ShaderType_Frag].push_back(InputRef(InputRef::File, samplerName, InputRef::Colour, names, numNames, forceLinear, samplerSetup)); }
        void AddFragColourPassInput(const char* samplerName, const char* name, uint32_t mipLevel = -1, uint32_t arraySlice = 0, const TextureSamplerSetup* samplerSetup = nullptr) { m_inputs[ShaderType_Frag].push_back(InputRef(InputRef::PassInput, samplerName, InputRef::Colour, &name, 1, false, samplerSetup, mipLevel, arraySlice)); }
        void AddFragDepthPassInput(const char* samplerName, const char* name, const bool skipDescriptorWrite = false) { m_inputs[ShaderType_Frag].push_back(InputRef(InputRef::PassInput, samplerName, InputRef::Depth, &name, 1, false, nullptr, TextureViewData::AllMips, TextureViewData::AllMips, skipDescriptorWrite)); }
        void AddFragStencilPassInput(const char* samplerName, const char* name) { m_inputs[ShaderType_Frag].push_back(InputRef(InputRef::PassInput, samplerName, InputRef::Stencil, &name, 1, false, nullptr)); }
        void AddFragCustomSampler(const char* samplerName, const TextureSamplerSetup& samplerSetup, const bool skipDescriptorWrite = false) { m_customSamplerSetups.push_back(MaterialSetup::CustomSamplerSetup(samplerName, ShaderType_Frag, samplerSetup, skipDescriptorWrite)); }
        void AddColourOutput(const char* name,
            BlendMode blendMode = BlendMode_None,
            LoadOp loadOp = LoadOp_DontCare,
            DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget,
            const glm::vec4* clearColour = nullptr,
            uint32_t numMips = 1,
            uint32_t baseMip = 0,
            uint32_t numLayers = 1,
            uint32_t baseLayer = 0) {
            m_outputs.push_back(ColorOutput(name, blendMode, loadOp, format, clearColour, numMips, baseMip, numLayers, baseLayer));
        }
        void AddDepthOutput(const char* name,
            uint32_t numMips = 1,
            uint32_t baseMip = 0,
            uint32_t numLayers = 1,
            uint32_t baseLayer = 0) {
            m_outputs.push_back(DepthOutput(name, numMips, baseMip, numLayers, baseLayer));
        }
        void AddCPUOutput(const char* name, DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget) { m_outputs.push_back(CPUOutput(name, format)); }
        void AddPrebuiltOutput(const OutputRef& outputRef) { m_outputs.push_back(outputRef); } // pass ColorOutput, DepthOutput, CPUOutput you have built yourself
        void SetRenderCallback(int callbackID) { m_renderCallbackID = callbackID; }
        void SetConstVertexData(GraphNode::Vertex* vertices) { m_constVertexData = vertices; }
        void SetDynamicVertexData(GraphNode::VertexData* vertexData) { assert(vertexData && vertexData->m_data); m_dynamicVertexData = vertexData; }
        void SetVertShader(const VertShaderData& shaderData) { m_shaderData[ShaderType_Vert] = shaderData; }
        void SetFragShader(const FragShaderData& shaderData) { m_shaderData[ShaderType_Frag] = shaderData; }
        void SetIsResult() { m_isResult = true; } // a PostProcess contains a number of PassSetups, only one will be the result (ie. input of next PostProcess). must be single output
        void SetSize(unsigned int width, unsigned int height) { m_width = width; m_height = height; }
        void ReduceSize(int scale) { m_width /= scale; m_height /= scale; }
        void SetDepth(unsigned int depth) { m_depth = depth; } // intended for CPUOutput, everything else is consistently 2D
        void SetOneShot() { m_oneShot = true; }
        void SetPipelineStateVariant(const PipelineStateVariant& variant) { m_pipelineStateVariant = &variant; }
        void SetDepthTest(bool depthTest) { m_depthTest = depthTest; }
        void SetDepthWrite(bool depthWrite) { m_depthWrite = depthWrite; }
        void SetStencilClear(bool stencilClear) { m_stencilClear = stencilClear; }
        void SetStencilTest(StencilTest stencilTest) { m_stencilTest = stencilTest; }
        void SetEnabledFlagPtr(bool* enabledFlagPtr) { m_enabledFlagPtr = enabledFlagPtr; }

    //private:
        struct Base
        {
            Base(const char** name, const size_t numNames)
                : m_skipDescriptorWrite(false)
            {
                const char** tail = name + numNames;
                for (const char** n = name; n < tail; ++n)
                    m_names.push_back(*n);
            }

            // output: name of render target
            // input:  name of render target we reference, or filename(s)
            std::vector<std::string>    m_names;
            bool                        m_skipDescriptorWrite;
        };

        struct InputRef : public Base
        {
            enum Type { PassInput, File };
            enum Aspect { Colour, Depth, Stencil }; // TODO: use of this is EXTREMELY skeletal currently, we want to favour this over isDepthStencil kinda checks
            InputRef(Type type, const char* samplerName, Aspect aspect, const char** names, const size_t numNames, bool forceLinear, const TextureSamplerSetup* samplerSetup,
                uint32_t mipLevel = TextureViewData::AllMips, uint32_t layerIndex = TextureViewData::AllLayers, const bool skipDescriptorWrite = false)
                : Base(names, numNames) 
                , m_samplerName(samplerName)
                , m_aspect(aspect)
                , m_type(type)
                , m_forceLinear(forceLinear)
            {
                m_skipDescriptorWrite = skipDescriptorWrite;

                m_viewData.m_mipIndex = mipLevel;
                m_viewData.m_layerIndex = layerIndex;

                if (samplerSetup)
                    m_samplerSetup = *samplerSetup;
                else if (m_type == PassInput)
                    m_samplerSetup.m_uAddressing = m_samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
            }

            // Material
            const char* m_samplerName;
            Type                        m_type;
            Aspect                      m_aspect;
            bool                        m_forceLinear;
            TextureViewData             m_viewData;
            TextureSamplerSetup         m_samplerSetup;
        };

        struct OutputRef : public Base
        {
            OutputRef(const char* name, OutputType type, BlendMode blendMode = BlendMode_None, LoadOp loadOp = LoadOp_DontCare,
                DeviceRenderTargetFormat format = DeviceRenderTargetFormat_ARGB_Float,
                const glm::vec4* clearColour = nullptr,
                uint32_t numMips = 1, uint32_t baseMip = 0,
                uint32_t numLayers = 1, uint32_t baseLayer = 0)
                : Base(&name, 1)
                , m_type(type)
                , m_format(format)
                , m_loadOp(loadOp)
                , m_useCustomClear(false)
                , m_skipDescriptorWrite(false)
                , m_blendMode(blendMode) // TODO: does this need crc somewhere?
                , m_numMips(numMips)
                , m_numLayers(numLayers)
            {
                m_viewData.m_mipIndex = baseMip;
                m_viewData.m_layerIndex = baseLayer;

                if (clearColour)
                {
                    m_useCustomClear = true;
                    m_customClearColour = *clearColour;
                }
            }

            // Graph -> AttachmentRef
            OutputType                  m_type;
            DeviceRenderTargetFormat    m_format;
            LoadOp                      m_loadOp;
            bool                        m_useCustomClear;
            bool                        m_skipDescriptorWrite;
            glm::vec4                   m_customClearColour;
            uint32_t                    m_numMips;
            uint32_t                    m_numLayers;
            TextureViewData             m_viewData;
            // Pipeline
            BlendMode                   m_blendMode;
        };

    public:
        // weird placeholder
        struct PublicInputRef : public InputRef
        {
        };

        // slightly experimental derived classes: the Add*Output() helpers above have a lot of default parameters already.
        // it seems helpful if you can create the structures in locals then use methods to set any extra parmas, we'll see.
        struct ColorOutput : public OutputRef
        {
            ColorOutput(
                const char* name,
                BlendMode blendMode = BlendMode_None,
                LoadOp loadOp = LoadOp_DontCare,
                DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget,
                const glm::vec4* clearColour = nullptr,
                uint32_t numMips = 1,
                uint32_t baseMip = 0,
                uint32_t numLayers = 1,
                uint32_t baseLayer = 0) : OutputRef(name, OutputType::Default, blendMode, loadOp, format, clearColour, numMips, baseMip, numLayers, baseLayer) {}
        };

        struct DepthOutput : public OutputRef
        {
            DepthOutput(
                const char* name,
                uint32_t numMips = 1,
                uint32_t baseMip = 0,
                uint32_t numLayers = 1,
                uint32_t baseLayer = 0) : OutputRef(name, OutputType::Depth, BlendMode_None, LoadOp_DontCare, num_DeviceRenderTargetFormat, nullptr, numMips, baseMip, numLayers, baseLayer) {}
            void SetSkipDescriptorWrite() { m_skipDescriptorWrite = true; }
        };

        struct CPUOutput : public OutputRef
        {
            CPUOutput(const char* name, DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget) : OutputRef(name, OutputType::CPU, BlendMode_None, LoadOp_DontCare, format) {}
        };

    private:
        std::string                 m_name;
        std::vector<InputRef>       m_inputs[num_ShaderType];
        std::vector<OutputRef>      m_outputs;
        std::vector<MaterialSetup::CustomSamplerSetup> m_customSamplerSetups;
        int                         m_renderCallbackID;  // if !=0, we'll callback Render() with this id instead of running the below shader
        GraphNode::Vertex*          m_constVertexData;
        GraphNode::VertexData*      m_dynamicVertexData;
        ShaderData                  m_shaderData[num_ShaderType];
        bool                        m_isResult;
        bool                        m_oneShot;
        // all outputs share the same dimensions (Vulkan FrameBuffer rules)
        unsigned int                m_width;
        unsigned int                m_height;
        unsigned int                m_depth;
        // Pipeline: could roll these into a DepthStencilStateSetup and just pass that in. would also remove StencilTest enum
        bool                        m_depthTest;
        bool                        m_depthWrite;
        StencilTest                 m_stencilTest;
        bool                        m_stencilClear;
        const PipelineStateVariant* m_pipelineStateVariant;
        bool* m_enabledFlagPtr;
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
            InputRef(const char* samplerName, ResourceHandle hResource, ShaderType shaderType)
                : m_samplerName(samplerName)
                , m_hResource(hResource)
                , m_shaderType(shaderType)
            {
            }

            const char* m_samplerName;
            ResourceHandle          m_hResource;
            ShaderType              m_shaderType;

            Aspect                  m_aspect = Aspect::Colour;

            //bool                    m_forceLinear = false; // TODO can't remember if this should be a property of the Attachment or the AttachmentRef (ie. should this be here?)
            bool                    m_skipDescriptorWrite = false;
            TextureSamplerSetup* m_samplerSetup = nullptr;

            ViewData                m_viewData;
        };
        void AddInput(const InputRef& input) { m_inputs.push_back(input); }

        // TODO: Custom samplers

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
        ResourceHandle CreateColourOutput(const char* name, uint numMips, uint numLayers, DeviceRenderTargetFormat format, const OutputScale* outputScale = nullptr); // TODO: probably we can default 'format' to DeviceRenderTargetFormat_DefaultColourTarget, maybe even the others
        ResourceHandle CreateDepthOutput(const char* name, const OutputScale* outputScale = nullptr);
        ResourceHandle CreateCPUOutput(const char* name, DeviceRenderTargetFormat format, const OutputScale* outputScale = nullptr);

        ResourceHandle FindResourceByName(const char* name);

        ResourceHandle CreateFileInput(const ShaderType shaderType, const char* filename, const bool forceLinear = false, const TextureSamplerSetup* samplerSetup = nullptr);
        ResourceHandle CreateFileArrayInput(const ShaderType shaderType, const char** filenames, const size_t numNames, const bool forceLinear = false, const TextureSamplerSetup* samplerSetup = nullptr);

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
            ShaderType                  m_shaderType;
            bool                        m_forceLinear;
            const TextureSamplerSetup*  m_samplerSetup; // stack issues?
            std::vector<std::string>    m_inputFilenames;
        };
        std::vector<ResourceData> m_resources;

    private:
        Builder();

        ResourceHandle CreateGenericOutput(const char* name, DeviceRenderTargetFormat format, uint numMips, uint numLayers, const OutputScale* outputScale, GraphBuilder::OutputType outputType);
        ResourceHandle AddResource(const ResourceData& data);

        void CommonSetupOutputs(const PassSetup& inPassSetup, GraphBuilder::PassSetup& outPassSetup);
        void Common_CreatePasss(const GraphBuilder::PassSetup& outPassSetup);

    private:
        Graph* m_graph;
        BuilderParams& m_builderParams;
    };
}
