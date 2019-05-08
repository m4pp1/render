#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"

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
            if (output.m_isDepthStencil)
            {
                m_depthStencil = output.m_renderTarget;
                m_clearDepthStencil = (output.m_loadOp == RenderPassSetup::LoadOp_Clear);
            }
            else
            {
                m_outputs.push_back(output.m_renderTarget);
                m_clearOutputs.push_back(output.m_loadOp == RenderPassSetup::LoadOp_Clear);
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
        for(size_t i = 0; i < m_outputs.size(); ++i)
            if (m_clearOutputs[i])
                device->ClearRenderTarget(m_outputs[i], nullptr);

        device->PushDebugEvent(m_name.c_str());
        device->SetRenderTargets(
            m_outputs.data(),
            (unsigned int)m_outputs.size(),
            m_depthStencil,
            m_useReadOnlyDepthStencil);

        if (m_clearDepthStencil)
            device->ClearCurrentDepthStencil();
    }

    void End(Device* device)
    {
        device->PopDebugEvent();
    }

private:
    std::string m_name;
    std::vector<Texture*> m_outputs;
    std::vector<bool> m_clearOutputs;
    Texture* m_depthStencil;
    bool m_clearDepthStencil;
    bool m_useReadOnlyDepthStencil;
};