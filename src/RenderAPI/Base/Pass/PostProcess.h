// confusing: this class is derived externally, rather than internally
// so probably doesn't belong in Base/
// not really happy with any of this, but it's a start

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h" // for LoadOp, could fwd as 'enum'?

class Device;
class RenderPass;

class PostProcess
{
public:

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

    enum BlendMode
    {
        BlendMode_None,
        BlendMode_Add,
        BlendMode_Alpha,
        
        num_BlendMode
    };

    struct PassData
    {
        // probably a helper ctor is more useful
        PassData(const TemplateData& templateData)
            : m_width(templateData.m_width)
            , m_height(templateData.m_height)
            , m_output(nullptr)
            , m_vertShaderName(nullptr)
            , m_fragShaderName(nullptr)
            , m_vertUniformData(nullptr)
            , m_fragUniformData(nullptr)
            , m_isOutput(false)
            , m_blendMode(BlendMode_None)
            , m_loadOp(RenderPassSetup::LoadOp_DontCare)
        {
        }

        std::vector<const char*>    m_inputs;
        const char*                 m_output;
        const char*                 m_vertShaderName;
        const char*                 m_fragShaderName;
        UniformData*                m_vertUniformData;
        UniformData*                m_fragUniformData;
        bool                        m_isOutput;
        unsigned int                m_width;
        unsigned int                m_height;
        BlendMode                   m_blendMode;
        RenderPassSetup::LoadOp     m_loadOp;
        // TODO: blendMode
    };

    virtual void Update() {}
    virtual const char* GatherPassData(const TemplateData& templateData, std::vector<PassData>& passDatas) = 0;
};