#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"

class DX11RenderPass : public RenderPass
{
public:
    DX11RenderPass(const RenderPassSetup& renderPassSetup)
        : m_name(renderPassSetup.m_name)
    {
        for (const RenderPassSetup::Output& output : renderPassSetup.m_outputs)
        {
            m_outputs.push_back(output.m_renderTarget);
            m_clearOutputs.push_back(output.m_loadOp == RenderPassSetup::LoadOp_Clear);
        }

        m_depthStencil = renderPassSetup.m_depthStencil;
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
            false);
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
};