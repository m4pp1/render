#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "System/crc32.h"

class Texture;
class RenderPass;

extern void CRCTexture(RollingCRC& crc, Texture* texture);

struct RenderPassSetup
{
    enum LoadOp
    {
        LoadOp_Load,        // load original texture
        LoadOp_Clear,       // explicitly clear texture
        LoadOp_DontCare,    // previous contents don't matter (as we will overwrite them)

        num_LoadOp
    };

    struct Base
    {
        std::string             m_name;
        bool                    m_transitionToWrite;
        bool                    m_isDepthStencil;

        void CRC(RollingCRC& crc) const
        {
            crc.Add(m_transitionToWrite);
            crc.Add(m_isDepthStencil);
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
            crc.Add(m_blendMode);
            crc.Add(m_isPresent);
        }

        Texture*                m_renderTarget;
        LoadOp                  m_loadOp;
        BlendMode               m_blendMode;
        bool                    m_isPresent;
    };

    RenderPassSetup() {} // don't call this, it's purely for copy ctor

    RenderPassSetup(const char* name)
        : m_name(name)
        //, m_depthStencil(nullptr)
        //, m_clearDepthStencil(false)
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
    //Texture*                    m_depthStencil; // TODO: depth stencil should probably be an output, but transition rules would differ and we don't need a chain
    //bool                        m_clearDepthStencil; // needs fleshing out into LoadOp, StoreOp
};

class RenderPass
{
public:
    virtual ~RenderPass() {}

protected:
    RenderPass() {}
    RenderPass(const RenderPass&);
};