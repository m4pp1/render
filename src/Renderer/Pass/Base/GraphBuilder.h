/*
 * general design goals
 * - a more readable and modern render graph
 * - explicit declaration of render targets (also avoiding 'create if doesn't exist')
 *   as per the internals, we destinguish 1/ creation of resources 2/ referencing of resources (eg. subresources, certain Aspects)
 * - where possible favour handles over names
 * - less monolithic pass setup
 * - more 'create on the fly', rather than heavy queueing (of a whole GraphNode's passes)
 * - where possible
 *   - use public data to reduce header length
 *   - use mandatory params where we need to encourage caller to think about requirements
 *   - make it possible to create majority of OutputRef/InputRef as temporaries
 * 
 * PassSetup implementation
 * - want to be able to create passes as we go, 
 *   - means we fail early, ideally close to the cause
 *   - looking up previous passes becomes consistent, as they're all added to the same place
 * - however, to do that we need to know when we've finished initialising the Pass,
 *   which either requires separate: create pass, add inputs/outputs, add pass
 *   or we use a setup struct (i chose the latter)
 * - although using PassSetups becamse monolithic before, hopefully we can improve on that (didn't really work out :P)
 * 
 */

#pragma once

#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"  // for MaterialUniformSlot_Effect
#include "RenderAPI/Base/Pass/LoadOp.h"
#include "RenderAPI/DeviceTypes.h"
#include "Renderer/Pass/Base/GraphNode.h" // for GraphNode::[UniformData|StorageData|Vertex|VertexData] - includes presence bit odd, but is dependant on this anyway

struct PipelineStateVariant;
struct GraphPass;
class Graph;
struct Attachment;

namespace GraphBuilder2
{
    enum class ResourceHandle { Invalid = -1 };
    //enum class PassHandle { Invald }; << PassHandles would be useful in DebugGraphNode, but only due to the weird callback mechanism in GetAdditionalTransitions()

    //
    // an unpacked TextureViewData (possibly could benefit from some ctors)
    //

    struct ViewData
    {
        static const uint32_t   AllMips = -1;
        static const uint32_t   AllLayers = -1;

        uint32_t                m_numMips = 1;
        uint32_t                m_baseMip = 0;
        uint32_t                m_numLayers = 1;
        uint32_t                m_baseLayer = 0;
    };

    //
    // inputs/output references: 
    // - inputs/ouputs are initially created, which return ResourceHandles
    // - inside a PassSetup, we provide extra context by supplying [Input|Output]Refs
    // these are exclusively for use with PassSetup, but this reduces qualifiers
    //

    struct OutputRef
    {
        OutputRef(ResourceHandle hResource, LoadOp loadOp, BlendMode blendMode = BlendMode_None)
            : m_hResource(hResource)
            , m_loadOp(loadOp) // vulkanspeak: "DontCare" means you will write all pixels, ie. no need to clear or load
            , m_blendMode(blendMode)
        {
            assert(hResource != ResourceHandle::Invalid);
        }

        ResourceHandle              m_hResource;
        LoadOp                      m_loadOp = LoadOp::DontCare;
        BlendMode                   m_blendMode;
        DeviceRenderTargetFormat    m_format = DeviceRenderTargetFormat_DefaultColourTarget;
        const glm::vec4* m_clearColour = nullptr;
        ViewData                    m_viewData;
    };

    enum class Aspect
    {
        Colour  = 0x0001,
        Depth   = 0x0002,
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

        const char*             m_samplerName;
        ResourceHandle          m_hResource;
        ShaderType              m_shaderType;

        Aspect                  m_aspect;

        bool                    m_forceLinear = false;
        bool                    m_skipDescriptorWrite = false;
        TextureSamplerSetup*    m_samplerSetup = nullptr;

        ViewData                m_viewData;
    };

    //
    // Shaders
    //

    struct ShaderData : ShaderCodeSetup
    {
        ShaderData(const char* filename, GraphNode::UniformData* uniformData = nullptr, const char* defines = nullptr, const char* entryPoint = nullptr)
            : ShaderCodeSetup(num_ShaderType, filename, nullptr)
        {
            if (uniformData)
                m_uniformData.push_back(uniformData);

            if (defines)
                AddCommaDelimitedDefinesString(defines);

            if (entryPoint)
                m_entryPoint = entryPoint;
        }
        ShaderData() : ShaderCodeSetup() {} // for m_shaderData[] below

        const bool HasShader() const { return m_filename.size() != 0; }

        std::vector<GraphNode::UniformData*>   m_uniformData;  // both Frag only atm
        std::vector<GraphNode::StorageData*>   m_storageData;  // both Frag only atm
    };

    //
    // PassSetup
    // 
    // #WeirdCallback handles odd cases which don't seem that callbacky to me
    // - see GraphPass::Attach(): we're a callback pass, but have specified a shader
    //

    class PassSetup
    {
    public:
        PassSetup() {}

        void AddOutput(OutputRef& output) { m_outputs.push_back(output); }
        void AddInput(const InputRef& input) { m_inputs.push_back(input); }

        // general pass properties

        bool                            m_isResult = false; // a PostProcess contains a number of PassSetups, only one will be the result (ie. input of next PostProcess). must be single output
        bool                            m_oneShot = false;
        unsigned int                    m_depth = 1;

        void SetDynamicVertexData(GraphNode::VertexData* vertexData) { assert(vertexData && vertexData->m_data); m_dynamicVertexData = vertexData; }
        void SetVertShader(const ShaderData& shaderData) { m_shaderData[ShaderType_Vert] = shaderData; }
        void SetFragShader(const ShaderData& shaderData) { m_shaderData[ShaderType_Frag] = shaderData; }
        GraphNode::Vertex*              m_constVertexData = nullptr;
        const PipelineStateVariant*     m_pipelineStateVariant = nullptr;
        bool*                           m_enabledFlagPtr = nullptr;
        int                             m_callbackID = -1;
        std::vector<MaterialSetup::CustomSamplerSetup> m_customSamplerSetups;

        struct DepthStencilState // simplified DepthStencilStateSetup (no disadvantage do declaring this inside the struct, as we don't need to refer to it externally)
        {
            bool                        m_depthTest = true;
            bool                        m_depthWrite = true;
            bool                        m_stencilPassIfSet = false;
            bool                        m_stencilPassIfClear = false;
            bool                        m_stencilClear = false;
        };
        DepthStencilState               m_depthStencil;

    private:
        // #WeirdCallback
        GraphNode::VertexData*          m_dynamicVertexData = nullptr;
        ShaderData                      m_shaderData[num_ShaderType];

        friend class Builder;
        std::vector<OutputRef>          m_outputs;
        std::vector<InputRef>           m_inputs;
    };

    //
    // Scale: helper struct for controlling Output sizes, relative to the global default target size (generally: the frame buffer size)
    //

    class Scale
    {
    public:
        Scale() {}
        static Scale FromDivisor(float Divisor);
        static Scale FromDimensions(uint X, uint Y, uint Z = 1);
        static Scale ForcedNative();

    private:
        friend class Builder;
        bool    m_fromBuilderParams = true;
        float   m_builderParamsDivisor = 1.0f;
        uint    m_sizeX = 0, m_sizeY = 0, m_sizeZ = 0;
    };

    //
    // SceneAlias helpers (not super generic, but preferable to explicit name lookup)
    //

    enum class Scene
    {
        Reflection,
        Main,
        Shadow,

        Num
    };

    enum class SceneOutput
    {
        DeferredDiffuse,
        DeferredNormals,
        DeferredSpecular,
        DeferredVelocity,
        Depth,
        Final,

        Num
    };

    //
    // BuilderParams: this is conceptually more stateful than Builder, hence ResourceHandle Get()ers
    //

    class BuilderParams
    {
    public:
        ResourceHandle          GetSource() const { return m_hSource; }
        ResourceHandle          GetLastEnabled() const;
        ResourceHandle          GetDepth() const { return m_hDepth; } // TODO: GlobalDepth is a better name, since Scenes can also have a depth
        ResourceHandle          GetSceneAlias(const Scene scene, SceneOutput sceneOutput) const;

        uint GetDefaultW() const { return m_templateData.m_width; }
        uint GetDefaultH() const { return m_templateData.m_height; }

    private:
        // bulk of this class can be considered internal state, largely to keep legacy path working
        friend class Builder;
        friend class Graph;

        // constant throughout the Graph
        Builder*                m_builder;      // clunky back-pointer so GetSource() etc methods work
        GraphNode::TemplateData m_templateData; // could replace with width and height, but doesn't accomplish anything, we're still dependant on GraphNode.h for other things
        ResourceHandle          m_hDepth;

        // varies per GraphNode
        ResourceHandle          m_hSource;
        GraphPass*              m_sourcePass;
        GraphPass*              m_lastEnabledPass;

        // varies per pass within the GraphNode
        GraphNode*              m_callerNode;
        bool                    m_isNewNode;
        int                     m_numResultsAdded;
        GraphPass*              m_resultPass;
    };

    //
    // Builder: called by Graph method, our GraphNode::Build() methods callback to that (weird, but convenient)
    //

    class Builder
    {
    public:
        Builder(Graph* graph, BuilderParams& builderParams);
        //const BuilderParams& GetParams() const { return m_builderParams; } << no longer needed and a bit mad, but still potentially useful as it reduces the objects we have to pass

        // resources
        ResourceHandle CreateColourOutput(const char* name, uint numMips, uint numLayers, DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget, const Scale* outputScale = nullptr);
        ResourceHandle CreateDepthOutput(const char* name, uint numMips, uint numLayers, const Scale* outputScale = nullptr);
        ResourceHandle CreateCPUOutput(const char* name, DeviceRenderTargetFormat format, const Scale* outputScale = nullptr);

        ResourceHandle FindResourceByName(const char* name);

        ResourceHandle CreateFileInput(const char* filename);
        ResourceHandle CreateFileArrayInput(const char** filenames, const size_t numNames);

        // aliases
        void SetAlias(const Scene scene, const SceneOutput sceneOutput, ResourceHandle resource);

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
                , m_attachment(nullptr)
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

        friend class BuilderParams;
        ResourceHandle m_aliases[(uint)Scene::Num][(uint)SceneOutput::Num];

    private:
        Builder();

        ResourceHandle CreateGenericOutput(const char* name, DeviceRenderTargetFormat format, uint numMips, uint numLayers, const Scale* outputScale, int outputType);
        ResourceHandle AddResource(const ResourceData& data);

        void CommonSetupOutputs(const PassSetup& inPassSetup, GraphBuilder::PassSetup& outPassSetup);
        void Common_CreatePasss(const GraphBuilder::PassSetup& outPassSetup);

        void ViewDataToTexutreViewData(const ViewData& inViewData, uint8_t& mipIndex, uint8_t& layerIndex) const;

    private:
        Graph* m_graph;
        BuilderParams& m_builderParams;
    };
}
