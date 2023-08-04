// a Pass contains a group of SubPasses which can be easily defined.
// generally they'll be full-screen and it'll do most of the work for you,
// but you can also define RenderCallbacks
// 
// user derives Pass
// - implements GatherSubPassSetups() to define passes
// - additional UniformData can be supplied and triggered for update
// PassChain
// - add your PostProcess here
// - On Attach() it populates it's SubPass array
// SubPass contains
// - Vertex buffer
// - Material (textures & UBOs)
// - Pipeline (blend, rasteriser etc state)
// - RenderPass (baked inputs, outputs)

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"  // for MaterialUniformSlot_Effect
#include "RenderAPI/Base/Texture/TextureView.h"
#include "RenderAPI/DeviceTypes.h"
#include "Tweak/TweakClass.h"

class Device;
class Pass;
class Material;
class Texture;
struct PipelineStateVariant;
struct ShadowCallback;

class GraphNode : public TweakClass
{
public:
    GraphNode(const char* name)
        : m_name(name)
        , m_enabled(true) 
        , m_toggledCallbackClass(nullptr)
    {
        char tweakName[256];
        sprintf(tweakName, "PostProc.%s.Enabled", m_name);
        RegisterBool(tweakName, m_enabled, 0);
    }
    virtual ~GraphNode()
    {
    }

    //
    // helper structs
    //

    struct TemplateData
    {
        unsigned int                m_width;
        unsigned int                m_height;
    };

    struct UniformData
    {
        void Init(const char* bufferName, void* data, size_t numBytes/*, uint32_t bufferID = MaterialUniformSlot_Effect*/)
        {
            m_bufferName = bufferName;//m_bufferID = bufferID;
            m_data = data;
            m_numBytes = numBytes;
            m_dirty = true;
        }

        const char*                 m_bufferName;
        //uint32_t                    m_bufferID;
        void*                       m_data;
        size_t                      m_numBytes;
        bool                        m_dirty;    // set this from your Update()
    };

    struct StorageData // clunky clone of MaterialSetup's StorageBufferSetup?
    {
        StorageData() : m_dirty(false) {}

        const char*                 m_bufferName;
        //uint32_t                    m_bufferID;
        void*                       m_data;
        size_t                      m_structSize;
        size_t                      m_numStructs;
        bool                        m_dirty;
    };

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

    struct Vertex
    {
        glm::vec3   pos;
        glm::vec2   uv;
    };

    struct VertexData
    {
        VertexData() : m_data(nullptr), m_dirty(false) {}

        Vertex*     m_data;
        bool        m_dirty;
    };

    struct ShaderData : ShaderCodeSetup
    {
        ShaderData(ShaderType shaderType, const char* filename, UniformData* uniformData = nullptr, const char* defines = nullptr, const char* entryPoint = nullptr, const char* profile = nullptr)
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

        std::vector<UniformData*>   m_uniformData;  // both Frag only atm
        std::vector<StorageData*>   m_storageData;  // both Frag only atm
    };

    struct VertShaderData : ShaderData
    {
        VertShaderData(const char* filename, UniformData* uniformData = nullptr, const char* defines = nullptr, const char* entryPoint = nullptr, const char* profile = nullptr)
            : ShaderData(ShaderType_Vert, filename, uniformData, defines, entryPoint, profile)
        {
        }
    };

    struct FragShaderData : ShaderData
    {
        FragShaderData(const char* filename, UniformData* uniformData = nullptr, const char* defines = nullptr, const char* entryPoint = nullptr, const char* profile = nullptr)
            : ShaderData(ShaderType_Frag, filename, uniformData, defines, entryPoint, profile)
        {
        }
    };

    struct SubPassSetup // TODO: PassSetup
    {
    private:
        struct OutputRef;
    public:
        friend struct GraphPass;
        friend class Graph;

        static constexpr const char* AttachmentNameSource       = "source";
        static constexpr const char* AttachmentNameLastEnabled  = "lastEnabled";
        static constexpr const char* AttachmentNameDepth        = "depth";

        // probably a helper ctor is more useful
        SubPassSetup(const TemplateData& templateData, const char* name)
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
        void AddFragColourPassInput(const char* samplerName, const char* name, uint32_t mipLevel = -1, uint32_t arraySlice = 0, const TextureSamplerSetup* samplerSetup = nullptr)  { m_inputs[ShaderType_Frag].push_back(InputRef(InputRef::PassInput, samplerName, InputRef::Colour, &name, 1, false, samplerSetup, mipLevel, arraySlice)); }
        void AddFragDepthPassInput(const char* samplerName, const char* name, const bool skipDescriptorWrite = false)   { m_inputs[ShaderType_Frag].push_back(InputRef(InputRef::PassInput, samplerName, InputRef::Depth, &name, 1, false, nullptr, TextureViewData::AllMips, TextureViewData::AllMips, skipDescriptorWrite)); }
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
            uint32_t baseLayer = 0)                                             { m_outputs.push_back(ColorOutput(name, blendMode, loadOp, format, clearColour, numMips, baseMip, numLayers, baseLayer)); }
        void AddDepthOutput(const char* name,
            uint32_t numMips = 1,
            uint32_t baseMip = 0,
            uint32_t numLayers = 1,
            uint32_t baseLayer = 0)                                             { m_outputs.push_back(DepthOutput(name, numMips, baseMip, numLayers, baseLayer)); }
        void AddCPUOutput(const char* name, DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget) { m_outputs.push_back(CPUOutput(name, format)); }
        void AddPrebuiltOutput(const OutputRef& outputRef)                      { m_outputs.push_back(outputRef); } // pass ColorOutput, DepthOutput, CPUOutput you have built yourself
        void SetRenderCallback(int callbackID)                                  { m_renderCallbackID = callbackID; }
        void SetConstVertexData(Vertex* vertices)                               { m_constVertexData = vertices; }
        void SetDynamicVertexData(VertexData* vertexData)                       { assert(vertexData && vertexData->m_data); m_dynamicVertexData = vertexData; }
        void SetVertShader(const VertShaderData& shaderData)                    { m_shaderData[ShaderType_Vert] = shaderData; }
        void SetFragShader(const FragShaderData& shaderData)                    { m_shaderData[ShaderType_Frag] = shaderData; }
        void SetIsResult()                                                      { m_isResult = true; } // a PostProcess contains a number of PassSetups, only one will be the result (ie. input of next PostProcess). must be single output
        void SetSize(unsigned int width, unsigned int height)                   { m_width = width; m_height = height; }
        void ReduceSize(int scale)                                              { m_width /= scale; m_height /= scale; }
        void SetDepth(unsigned int depth)                                       { m_depth = depth; } // intended for CPUOutput, everything else is consistently 2D
        void SetOneShot()                                                       { m_oneShot = true; }
        void SetPipelineStateVariant(const PipelineStateVariant& variant)       { m_pipelineStateVariant = &variant; }
        void SetDepthTest(bool depthTest)                                       { m_depthTest = depthTest; }
        void SetDepthWrite(bool depthWrite)                                     { m_depthWrite = depthWrite; }
        void SetStencilClear(bool stencilClear)                                 { m_stencilClear = stencilClear; }
        void SetStencilTest(StencilTest stencilTest)                            { m_stencilTest = stencilTest; }
        void SetEnabledFlagPtr(bool* enabledFlagPtr)                            { m_enabledFlagPtr = enabledFlagPtr;}

    private:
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
            const char*                 m_samplerName;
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

            // PassChain -> AttachmentRef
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
        Vertex*                     m_constVertexData;
        VertexData*                 m_dynamicVertexData;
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
        bool*                       m_enabledFlagPtr;
    };

    //
    // methods
    // (all methods act on the entire Pass unless "SubPass" is part of the method name)
    //

    virtual void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) = 0;

    virtual void Attach(Device* device) {}

    virtual void Update(const TemplateData& templateData) {}

    struct AdditionalTransition // move this after Update()
    {
        AdditionalTransition(Texture* texture, TextureViewData* viewData = nullptr) : m_texture(texture), m_name(nullptr), m_samplerName(nullptr), m_optional(false) { InitViewData(viewData); }
        AdditionalTransition(const char* existingAttachmentName, bool optional, TextureViewData* viewData = nullptr) : m_texture(nullptr), m_name(existingAttachmentName), m_samplerName(nullptr), m_optional(optional) { InitViewData(viewData); }

        void InitViewData(TextureViewData* viewData)
        {
            if (viewData)
                m_viewData = *viewData;
            else
            {
                m_viewData.m_mipIndex = TextureViewData::AllMips;
                m_viewData.m_layerIndex = TextureViewData::AllLayers;
            }
        }

        Texture*        m_texture;      // texture pointer, or
        const char*     m_name;         // texture name
        TextureViewData m_viewData;
        const char*     m_samplerName;  // specifying a sampler name tells PassChain to create a material for you, despite this being a temporary texture
        bool            m_optional = false;
    };
    virtual bool MayNeedAdditionalTransitions() { return false; }
    virtual void GetAdditionalTransitions(const int subPassIndex, const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& outputTextures, std::vector<AdditionalTransition>& additionalTransitions) {}

    virtual void Begin(Device* device) {}
    struct RenderData
    {
        struct Output
        {
            Texture*            m_texture;
            TextureViewData     m_viewData;
        };

        std::vector<Output>     m_outputs;
        Material*               m_input;
        int                     m_callbackID;
    };
    virtual void Attach_SetOutputTextures(Device* device, const std::vector<Texture*>& outputTextures, const std::vector<MaterialSetup::CustomSamplerSetup>& customSamplerSetups) {} // TODO: we can probably roll this into Attach()
    virtual void PreRenderSubPass(Device* device, const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& tempTextures, const int callbackID) {} // possibly this should just take something like RenderData&
    virtual void RenderSubPass(Device* device, const RenderData& renderData) {} // called if m_debugCallbackID != -1
    virtual void End(Device* device) {}
    virtual void Detach(Device* device) {}

    const char* GetName() const { return m_name; }
    const bool IsEnabled() const { return m_enabled; }

protected:
    // this is very weird :P
    friend class Graph;
    class ToggledCallbackClass
    {
    public:
        ToggledCallbackClass() {}
        virtual ~ToggledCallbackClass() {}
        virtual void EnableToggled() {}
    };

    void AttachToPassChain(class ToggledCallbackClass* callbackClass) { m_toggledCallbackClass = callbackClass; } // TODO: AttachToGraph()

    void TweakEventRaised(int id) override
    {
        if (id == 0 && m_toggledCallbackClass)
        {
            id = id;
            //m_toggledCallbackClass->EnableToggled(); // TODO: #StaticPassRelic
        }
    }

    void SetEnabled(const bool enabled) { m_enabled = enabled; }

private:
    const char* m_name;
    bool m_enabled;
    ToggledCallbackClass* m_toggledCallbackClass;
};