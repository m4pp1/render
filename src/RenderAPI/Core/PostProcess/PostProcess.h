// confusing: this class is derived externally, rather than internally
// so probably doesn't belong in Base/
// not really happy with any of this, but it's a start

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "Tweak/TweakClass.h"

class Device;
class RenderPass;

class PostProcess : public TweakClass
{
public:
    PostProcess(const char* name) : m_name(name) {}
    virtual ~PostProcess() {}

    struct UniformData
    {
        void Init(void* data, size_t numBytes)
        {
            m_data = data;
            m_numBytes = numBytes;
            m_dirty = true;
        }

        void*                       m_data;
        size_t                      m_numBytes;
        bool                        m_dirty;    // set this from your Update()
    };

    struct TemplateData
    {
        unsigned int                m_width;
        unsigned int                m_height;
    };

    struct PassSetup
    {
        static constexpr const char* AttachmentNameSource = "source"; // TODO: use me more!
        static constexpr const char* AttachmentNameDepth = "depth";

        // probably a helper ctor is more useful
        PassSetup(const TemplateData& templateData, const char* name)
            : m_name(name)
            , m_renderCallbackID(-1)
            , m_width(templateData.m_width)
            , m_height(templateData.m_height)
            , m_vertShaderName(nullptr)
            , m_fragShaderName(nullptr)
            , m_vertUniformData(nullptr)
            , m_fragUniformData(nullptr)
            , m_isResult(false)
            , m_blendMode(BlendMode_None)
            , m_isMainPass(false)
            //, m_useDepthStencil(false)
            , m_writesAllPixels(true)
        {
        }

        const char*                 m_name;
        std::vector<const char*>    m_inputs;
        std::vector<const char*>    m_outputs;
        //std::vector<const char*>    m_vertInputs;
        int                         m_renderCallbackID;  // if !=0, we'll callback Render() with this id instead of running the below shader
        const char*                 m_vertShaderName;
        const char*                 m_fragShaderName;
        UniformData*                m_vertUniformData;
        UniformData*                m_fragUniformData;
        bool                        m_isResult;         // a PostProcess contains a number of PassSetups, only one will be the result (ie. input of next PostProcess). i guess: must be single output
        unsigned int                m_width;
        unsigned int                m_height;
        BlendMode                   m_blendMode;
        bool                        m_isMainPass; // is the main pass for this PassChain
        //bool                        m_useDepthStencil;
        bool                        m_writesAllPixels; // if we write all pixels, we can use LoadOp_DontCare, else must use LoadOp_Clear
    };

    virtual void Update(const TemplateData& templateData) {}
    virtual void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups) = 0;
    virtual void Render(Device* device, const int callbackID) {} // called if m_debugCallbackID != -1

    const char* GetName() const { return m_name; }

private:
    const char* m_name;
};