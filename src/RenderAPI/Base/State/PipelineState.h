#pragma once
#include "stdafx.h"
#include "RenderAPI/DeviceTypes.h"
#include "RenderAPI/Base/State/RasteriserStateSetup.h"
#include "RenderAPI/Base/State/DepthStencilStateSetup.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/DeviceTypes.h"
#include "System/crc32.h"

class LightingConfig;
class ShaderCode;
class VertexLayout;

struct PipelineStateSetup
{
    PipelineStateSetup(
        std::shared_ptr<const ShaderCode> vertexCode,
        std::shared_ptr<const ShaderCode> fragmentCode,
        std::shared_ptr<const VertexLayout> vertexLayout,
        const DeviceTopology topology)
        : m_vertexCode(vertexCode)
        , m_fragmentCode(fragmentCode)
        , m_vertexLayout(vertexLayout)
        , m_topology(topology)
    {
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

        // these are pointers, but i think we'll be ok
        crc.Add(m_overrideLightingConfig);
        crc.Add(m_vertexCode.get());
        crc.Add(m_fragmentCode.get());
        crc.Add(m_vertexLayout.get());
        crc.Add(m_topology);
        
        return crc.Get();
    }

    const LightingConfig*   m_overrideLightingConfig;
    RasteriserStateSetup    m_rasterisation;
    DepthStencilStateSetup  m_depthStencil;
    BlendStateSetup                 m_defaultBlend;
    std::vector<BlendStateSetup>    m_perPassBlend; // if contains any elements, use those (mainly for Pass), otherwise we'll just use m_defaultBlend for all

    // avoid setting these directly, use the ctor instead
    // these are public to avoid having 'friend' this struct to each platform implementation
    const std::shared_ptr<const ShaderCode>     m_vertexCode;
    const std::shared_ptr<const ShaderCode>     m_fragmentCode;
    const std::shared_ptr<const VertexLayout>   m_vertexLayout;
    const DeviceTopology    m_topology;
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
    {
    }

    ShaderDefineVector      m_additionalDefines[num_ShaderType];
    bool                    m_setStencilWrite;
    bool                    m_forceWireframe;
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
