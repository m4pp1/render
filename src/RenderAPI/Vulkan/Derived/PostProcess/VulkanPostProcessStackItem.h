#include "stdafx.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Base/Pass/PostProcess.h"

class Device;
class SwapChain;
class VertexBuffer;
class PipelineState;
class Material;

struct BuiltPassData
{
    void Attach(Device* device, const SwapChain& swapChain, const bool isFinal);
    void Detach();

    void Render(Device* device, const size_t swapIndex);

    PostProcess::PassData           m_passData;
    int                             m_postProcessIndex;

    const char*                     m_passName;
    VertexBuffer*                   m_vertexBuffer;
    PipelineState*                  m_pipeline;
    PostProcess::UniformData*       m_fragUniformData;
    VulkanRenderPass*               m_renderPass;
    std::vector<VulkanRenderPass*>  m_renderPassInputs;
    std::vector<Material*>          m_materials;
};
