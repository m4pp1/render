#include "stdafx.h"
#include "RenderAPI/Base/Pass/Pass.h"
#include "RenderAPI/DX11/DX11Globals.h"
#include "RenderAPI/DX11/Derived/Texture/DX11DepthStencilTexture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11RenderTargetTexture.h"

class DX11Pass : public Pass
{
public:
    DX11Pass(const PassSetup& renderPassSetup)
        : m_name(renderPassSetup.m_name)
        , m_fake(renderPassSetup.m_fakePass)
    {
        m_depthTarget.m_texture = nullptr;
        m_depthTarget.m_clearDepthStencil = false;
        m_depthTarget.m_useReadOnlyDepthStencil = false;

        for (const PassSetup::Output& output : renderPassSetup.m_outputs)
        {
            if (output.IsDepthStencil())
            {
                m_depthTarget.m_texture = static_cast<DX11DepthStencilTexture*>(output.m_texture);
                m_depthTarget.m_viewData = output.m_viewData;
                m_depthTarget.m_clearDepthStencil = (output.m_loadOp == PassSetup::LoadOp_Clear);
            }
            else
            {
                m_targets.push_back(
                    Target(
                        static_cast<DX11RenderTargetTexture*>(output.m_texture), output.m_viewData,
                        output.m_loadOp == PassSetup::LoadOp_Clear, output.m_clearColour));
            }
        }

        for (const PassSetup::Input& input : renderPassSetup.m_inputs)
            if (input.m_texture && input.m_texture == m_depthTarget.m_texture)
                m_depthTarget.m_useReadOnlyDepthStencil = true;
    }

    ~DX11Pass()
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

        ID3D11DepthStencilView* dsv = nullptr;
        if (m_depthTarget.m_texture)
            if (m_depthTarget.m_useReadOnlyDepthStencil)
                dsv = m_depthTarget.m_texture->GetReadOnlyDSV(m_depthTarget.m_viewData);
            else
                dsv = m_depthTarget.m_texture->GetDSV(m_depthTarget.m_viewData);

        device->PushDebugEvent(m_name.c_str());

        if (m_fake == false)
        {
            for (const Target& target : m_targets)
                if (target.m_clear)
                    device->ClearRenderTarget(target.m_texture, &target.m_colour, target.m_viewData.m_layerIndex);

            gDX11.SetRenderTargets(rtView, (unsigned int)m_targets.size(), dsv);

            if (m_depthTarget.m_clearDepthStencil)
                gDX11.ClearCurrentDepthStencil();
        }
    }

    void End(Device* device)
    {
        device->PopDebugEvent();
    }

private:
    struct Target // TODO: rename ColourTarget, or similar
    {
        Target(DX11RenderTargetTexture* texture, const TextureViewData& viewData, const bool clear, const glm::vec4& colour)
            : m_texture(texture)
            , m_viewData(viewData)
            , m_clear(clear)
            , m_colour(colour)
        {
        }

        DX11RenderTargetTexture*    m_texture;
        TextureViewData             m_viewData;
        bool                        m_clear;
        glm::vec4                   m_colour;
    };
    struct DepthTarget
    {
        DX11DepthStencilTexture*    m_texture;
        TextureViewData             m_viewData;
        bool                        m_clearDepthStencil;
        bool                        m_useReadOnlyDepthStencil;
    };

    std::string m_name;
    std::vector<Target> m_targets;
    DepthTarget m_depthTarget;
    bool m_fake;
};