#pragma once
#include "stdafx.h"
#include "RenderAPI/DeviceTypes.h"
#include "RenderAPI/Base/State/RasteriserStateSetup.h"
#include "RenderAPI/Base/State/DepthStencilStateSetup.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Core/Light/LightingConfig.h"
#include "RenderAPI/DeviceTypes.h"
#include "System/crc32.h"

struct PipelineStateSetup
{
    PipelineStateSetup(
        const VertexLayoutSetup& vertLayoutSetup,
        const ShaderCodeSetup& vertCodeSetup,
        const ShaderCodeSetup& fragCodeSetup,
        const DeviceTopology topology,
        LightingConfig* lightingConfig = nullptr)
        : m_vertLayoutSetup(vertLayoutSetup)
        , m_vertCodeSetup(vertCodeSetup)
        , m_fragCodeSetup(fragCodeSetup)
        , m_topology(topology)
        , m_hasLightingConfig(false)
        //, m_renderPassHash(0)
    {
        if (lightingConfig)
        {
            m_hasLightingConfig = true;
            m_lightingConfig = *lightingConfig;
        }
    }

    uint32_t Hash() const
    {
        RollingCRC crc;
        
        // these are POD
        crc.Add(m_rasterisation);
        crc.Add(m_depthStencil);
        crc.Add(m_defaultBlend);
        for (const BlendStateSetup& bsSetup : m_perPassBlend)
            crc.Add(bsSetup);

        m_vertLayoutSetup.CRC(crc);
        m_vertCodeSetup.CRC(crc);
        m_fragCodeSetup.CRC(crc);
        crc.Add(m_topology);

        if (m_hasLightingConfig)
            crc.Add(m_lightingConfig);

        //crc.Add(m_renderPassHash);
        
        return crc.Get();
    }

    const LightingConfig* GetLightingConfig() const
    {
        return m_hasLightingConfig ? &m_lightingConfig : nullptr;
    }

    RasteriserStateSetup            m_rasterisation;
    DepthStencilStateSetup          m_depthStencil;
    BlendStateSetup                 m_defaultBlend;
    std::vector<BlendStateSetup>    m_perPassBlend; // if contains any elements, use those (mainly for Pass), otherwise we'll just use m_defaultBlend for all

    // avoid setting these directly, use the ctor instead
    // these are public to avoid having 'friend' this struct to each platform implementation
    const VertexLayoutSetup         m_vertLayoutSetup;
    const ShaderCodeSetup           m_vertCodeSetup;
    const ShaderCodeSetup           m_fragCodeSetup;
    const DeviceTopology            m_topology;

    // fiddly: data has been designed so struct can be memberwise copied
    bool                            m_hasLightingConfig;
    LightingConfig                  m_lightingConfig;       // always use GetLightingConfig() to access this

    // VkGraphicsPipelineCreateInfo needs to specify a RenderPass to be compatible with
    // so we need something comparable here to ensure we don't match incompatible ones
    //uint32_t                        m_renderPassHash; // remove this as nothing uses it and it's more useful to let variants have different RenderPass setups anyway
};

class PipelineState
{
public:
    friend class Device; // so Device can call dtor

protected:
    PipelineState() {}
    PipelineState(const PipelineState&) = delete;
    virtual ~PipelineState() {}
};

// PipelineStateVariant can be push/pop'd globally to allow some runtime flexibility
// possibly it's clearer to move this out of Base/
struct PipelineStateVariant
{
    PipelineStateVariant()
        : m_setStencilWrite(false)
        , m_forceWireframe(false)
        , m_unoptimised(false)
    {
    }

    ShaderDefineVector      m_additionalDefines[num_ShaderType];
    bool                    m_setStencilWrite;
    bool                    m_forceWireframe;
    bool                    m_unoptimised;
    // add things like wireframe (or maybe full 'RasteriserStateSetup* override'), possibly pass specifics

    void ApplyTo(PipelineStateVariant& other) const
    {
        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            for (const ShaderDefine& define : m_additionalDefines[shaderType])
                other.m_additionalDefines[shaderType].push_back(define);

        if (m_setStencilWrite)
            other.m_setStencilWrite = true;
        if (m_forceWireframe)
            other.m_forceWireframe = true;
        if (m_unoptimised)
            other.m_unoptimised = true;
    }

    void Hash(RollingCRC& crc) const
    {
        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
            for (const ShaderDefine& define : m_additionalDefines[shaderType])
            {
                crc.Add(define.name);
                crc.Add(define.value);
            }
        }

        crc.Add(m_setStencilWrite);
        crc.Add(m_forceWireframe);
        crc.Add(m_unoptimised);
    }
};

class PipelineStateVariantStack
{
public:
    PipelineStateVariantStack() : m_hash(DefaultHash) {}

    void Push(const PipelineStateVariant& variant)
    {
        m_stack.push_back(variant);
        Rebuild();
    }

    void Pop()
    {
        m_stack.pop_back();
        Rebuild();
    }

    typedef uint32_t HashType;
    static constexpr HashType DefaultHash = 0;

    const HashType GetHash() const { return m_hash; }
    const PipelineStateVariant& GetData() const { return m_data; }

private:
    // potentially we could store hashes in the variant, 
    // but i don't imagine we'll push/pop frequently enough for it to be an issue
    void Rebuild()
    {
        RollingCRC crc;

        m_data = PipelineStateVariant();
        for (const PipelineStateVariant& variant : m_stack)
        {
            variant.ApplyTo(m_data);
            variant.Hash(crc);
        }

        m_hash = crc.Get();
    }

    std::vector<PipelineStateVariant>   m_stack;
    PipelineStateVariant                m_data;
    HashType                            m_hash;
};
