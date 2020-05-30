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
        , m_fake(renderPassSetup.m_fakePass)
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
                m_targets.push_back(
                    Target(
                        static_cast<DX11RenderTargetTexture*>(output.m_texture), output.m_viewData,
                        output.m_loadOp == RenderPassSetup::LoadOp_Clear, output.m_clearColour));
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
        ID3D11RenderTargetView* rtView[DX11Globals::MaxRenderTargets] = { 0 };
        assert(m_targets.size() <= DX11Globals::MaxRenderTargets);

        ID3D11RenderTargetView** ppView = rtView;
        for (const Target& target : m_targets)
        {
            DX11RenderTargetTexture* deviceTarget = target.m_texture;
            assert(deviceTarget);
            assert(deviceTarget->GetType() == Texture::RenderTarget);

            *ppView++ = deviceTarget->GetRTV(target.m_viewData);
        }

        device->PushDebugEvent(m_name.c_str());

        if (m_fake == false)
        {
            for (const Target& target : m_targets)
                if (target.m_clear)
                    device->ClearRenderTarget(target.m_texture, &target.m_colour.x);

            gDX11.SetRenderTargets(
                rtView,
                (unsigned int)m_targets.size(),
                m_depthStencil,
                m_useReadOnlyDepthStencil);

            if (m_clearDepthStencil)
                gDX11.ClearCurrentDepthStencil();
        }
    }

    void End(Device* device)
    {
        device->PopDebugEvent();
    }

private:
    struct Target
    {
        Target(DX11RenderTargetTexture* texture, const TextureViewData& viewData, const bool clear, const DirectX::XMFLOAT4& colour)
            : m_texture(texture)
            , m_viewData(viewData)
            , m_clear(clear)
            , m_colour(colour)
        {
        }

        DX11RenderTargetTexture*    m_texture;
        TextureViewData             m_viewData;
        bool                        m_clear;
        DirectX::XMFLOAT4           m_colour;
    };

    std::string m_name;
    std::vector<Target> m_targets;
    Texture* m_depthStencil;
    bool m_clearDepthStencil;
    bool m_useReadOnlyDepthStencil;
    bool m_fake;
};