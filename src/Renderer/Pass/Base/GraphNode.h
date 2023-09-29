// a Pass contains a group of SubPasses which can be easily defined.
// generally they'll be full-screen and it'll do most of the work for you,
// but you can also define RenderCallbacks
// 
// user derives GraphNode
// - implements GatherPassSetups() to define passes
// - additional UniformData can be supplied and triggered for update
// Graph
// - add your PostProcess here
// - On Attach() it populates it's SubPass array
// GraphPass contains
// - Vertex buffer
// - Material (textures & UBOs)
// - Pipeline (blend, rasteriser etc state)
// - RenderPass (baked inputs, outputs)

#pragma once
#include "stdafx.h"
#include "Tweak/TweakClass.h"
#include "RenderAPI/Base/Texture/TextureView.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"  // for MaterialUniformSlot_Effect

// defines to try and deprecate old api (there is another #if to make Build() pure virtual)
#define GRAPH_BUILDER_DISABLE_LEGACY

class Device;
//class Pass;
class Material;
class Texture;
//struct ShadowCallback;

#ifdef GRAPH_BUILDER_DISABLE_LEGACY
#else
namespace GraphBuilder { struct PassSetup; }
#endif

namespace GraphBuilder2
{
    class Builder;
    struct BuilderParams;
    struct PassSetup;
    class Scale;
    enum class Scene; 
    enum class ResourceHandle;
    typedef void* PassHandle;
}

class GraphNode : public TweakClass
{
public:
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
    // methods
    // (all methods act on the entire Pass unless "SubPass" is part of the method name)
    //

    #if defined(GRAPH_BUILDER_DISABLE_LEGACY) && 1
    virtual bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) = 0; // alternative to GatherPassSetups(), called first
    #else
    virtual bool Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) { return false; } // alternative to GatherPassSetups(), called first
    #endif
    #ifndef GRAPH_BUILDER_DISABLE_LEGACY
    virtual void GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups) = 0;
    #endif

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
        const char*     m_samplerName;  // specifying a sampler name tells Graph to create a material for you, despite this being a temporary texture
        bool            m_optional = false;
    };
    virtual bool MayNeedAdditionalTransitions() { return false; }
    typedef GraphBuilder2::PassHandle PassHandle; // can likely just use GraphBuilder2::PassHandle directly when legacy path is removed
    virtual void GetAdditionalTransitions(PassHandle passHandle, const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& outputTextures, std::vector<AdditionalTransition>& additionalTransitions) {}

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

    void AttachToGraph(class ToggledCallbackClass* callbackClass) { m_toggledCallbackClass = callbackClass; }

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