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
    BuiltPassData(const PostProcess::PassData& passData, const char* passName);

    void Attach(Device* device, const SwapChain& swapChain, VulkanRenderPass* forcedOutputPass, const bool isFinal);
    void Detach();

    void UpdateUniformBuffers();
    void Render(Device* device, const size_t swapIndex);

    PostProcess::PassData           m_passData;
    int                             m_postProcessIndex;

    char                            m_passName[256];
    const char*                     m_targetName;
    VertexBuffer*                   m_vertexBuffer;
    PipelineState*                  m_pipeline;
    PostProcess::UniformData*       m_vertUniformData;
    PostProcess::UniformData*       m_fragUniformData;
    VulkanRenderPass*               m_renderPass;
    std::vector<VulkanRenderPass*>  m_renderPassInputs;
    std::vector<Material*>          m_materials;
};
