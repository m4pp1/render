#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/DX11/DX11Globals.h"

class DX11RenderPass : public RenderPass
{
public:
    DX11RenderPass(const RenderPassSetup& renderPassSetup)
        : m_name(renderPassSetup.m_name)
        , m_depthStencil(nullptr)
        , m_clearDepthStencil(false)
        , m_useReadOnlyDepthStencil(false)
    {
        for (const RenderPassSetup::Output& output : renderPassSetup.m_outputs)
        {
            if (output.IsDepthStencil())
            {
                m_depthStencil = output.m_texture;
                m_clearDepthStencil = (output.m_loadOp == RenderPassSetup::LoadOp_Clear);
            }
            else
            {
                m_outputs.push_back(TextureMipArray(output.m_texture, output.m_mipLevel, output.m_arraySlice));
                m_clearOutputs.push_back(ClearData(output.m_loadOp == RenderPassSetup::LoadOp_Clear, output.m_clearColour));
            }
        }

        for (const RenderPassSetup::Input& input : renderPassSetup.m_inputs)
            if (input.m_texture == m_depthStencil)
                m_useReadOnlyDepthStencil = true;
    }

    ~DX11RenderPass()
    {
    }

    void Begin(Device* device)
    {
        // surely this should be after the debug event?!
        for(size_t i = 0; i < m_outputs.size(); ++i)
            if (m_clearOutputs[i].m_clear)
                device->ClearRenderTarget(m_outputs[i].m_texture, &m_clearOutputs[i].m_colour.x);

        ID3D11RenderTargetView* rtView[DX11Globals::MaxRenderTargets] = { 0 };
        assert(m_outputs.size() <= DX11Globals::MaxRenderTargets);

        for (unsigned int i = 0; i < m_outputs.size(); ++i)
        {
            const TextureMipArray& textureMipArray = m_outputs[i];
            Texture* renderTarget = textureMipArray.m_texture;

            if (renderTarget)
            {
                assert(renderTarget->GetType() == Texture::RenderTarget);

                DX11RenderTargetTexture* deviceTarget = (DX11RenderTargetTexture*)renderTarget;
                assert(deviceTarget);

                TextureViewData viewData;
                viewData.m_mipSlice = textureMipArray.m_mipLevel;
                viewData.m_arrayIndex = textureMipArray.m_arraySlice;
                rtView[i] = deviceTarget->GetRTV(viewData);
            }
        }

        device->PushDebugEvent(m_name.c_str());
        gDX11.SetRenderTargets(
            rtView,
            (unsigned int)m_outputs.size(),
            m_depthStencil,
            m_useReadOnlyDepthStencil);

        if (m_clearDepthStencil)
            gDX11.ClearCurrentDepthStencil();
    }

    void End(Device* device)
    {
        device->PopDebugEvent();
    }

private:
    struct ClearData
    {
        ClearData(const bool clear, const DirectX::XMFLOAT4& colour) : m_clear(clear), m_colour(colour) {}

        bool                m_clear;
        DirectX::XMFLOAT4   m_colour;
    };

    std::string m_name;
    struct TextureMipArray
    {
        TextureMipArray(Texture* texture, uint32_t mipLevel, uint32_t arrayIndex)
            : m_texture(texture)
            , m_mipLevel(mipLevel)
            , m_arraySlice(arrayIndex)
        {
        }

        Texture* m_texture;
        uint32_t m_mipLevel;
        uint32_t m_arraySlice;
    };

    std::vector<TextureMipArray> m_outputs;
    std::vector<ClearData> m_clearOutputs;
    Texture* m_depthStencil;
    bool m_clearDepthStencil;
    bool m_useReadOnlyDepthStencil;
};