// confusing: this class is derived externally, rather than internally
// so probably doesn't belong in Base/
// not really happy with any of this, but it's a start

#pragma once
#include "stdafx.h"

class Device;
class RenderPass;

class PostProcess
{
public:

    virtual ~PostProcess() {}

    struct UniformData
    {
        void*                       m_data;
        size_t                      m_numBytes;
        bool                        m_dirty;    // set this from your Update()
    };

    struct PassData
    {
        // probably a helper ctor is more useful
        PassData()
            : m_output(nullptr)
            , m_vertShaderName(nullptr)
            , m_fragShaderName(nullptr)
            , m_fragUniformData(nullptr)
        {
        }

        std::vector<const char*>    m_inputs;
        const char*                 m_output;
        const char*                 m_vertShaderName;
        const char*                 m_fragShaderName;
        UniformData*                m_fragUniformData;
        bool                        m_isOutput;
        // TODO: width, height
        // TODO: blendMode
    };

    virtual void Update() {}
    virtual void GatherPassData(std::vector<PassData>& passDatas) = 0;
};