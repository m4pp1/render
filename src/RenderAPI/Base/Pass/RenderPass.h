#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Texture/TextureLayout.h"
#include "System/crc32.h"

class Texture;
class RenderPass;

extern void CRCTexture(RollingCRC& crc, Texture* texture); // just for RenderPass reuse in vulkan. same for CRC() methods below. TODO: use generic visitor pattern instead?

struct RenderPassSetup
{
    enum LoadOp
    {
        LoadOp_Load,        // load previous texture contents
        LoadOp_Clear,       // explicitly clear texture
        LoadOp_DontCare,    // previous contents don't matter (as we will overwrite them)

        num_LoadOp
    };

    struct Base
    {
        std::string             m_name;
        bool                    m_isDepthStencil;
        TextureLayout           m_needLayout;
        TextureLayout           m_nextLayout;

        void CRC(RollingCRC& crc) const
        {
            crc.Add(m_isDepthStencil);
            crc.Add(m_needLayout);
            crc.Add(m_nextLayout);
        }
    };

    struct Input : public Base
    {
        void CRC(RollingCRC& crc) const
        {
            Base::CRC(crc);
            CRCTexture(crc, m_texture);
            crc.Add(m_canBindAsInput);
        }

        Texture*                m_texture;
        bool                    m_canBindAsInput;
    };

    struct Output : public Base
    {
        void CRC(RollingCRC& crc) const
        {
            Base::CRC(crc);
            CRCTexture(crc, m_renderTarget);
            crc.Add(m_loadOp);
            crc.Add(m_isPresent);
            crc.Add(m_isFirstUse);
        }

        Texture*                m_renderTarget;
        LoadOp                  m_loadOp;
        DirectX::XMFLOAT4       m_clearColour;
        bool                    m_isPresent;
        bool                    m_isFirstUse;
    };

    RenderPassSetup() {} // don't call this, it's purely for copy ctor

    RenderPassSetup(const char* name)
        : m_name(name)
    {
    }

    void CRC(RollingCRC& crc) const
    {
        for (const Input& input : m_inputs)
            input.CRC(crc);

        for (const Output& output : m_outputs)
            output.CRC(crc);
    }

    std::string                 m_name;
    std::vector<Input>          m_inputs;
    std::vector<Output>         m_outputs;
};

class RenderPass
{
public:
    virtual ~RenderPass() {}

protected:
    RenderPass() {}
    RenderPass(const RenderPass&);
};