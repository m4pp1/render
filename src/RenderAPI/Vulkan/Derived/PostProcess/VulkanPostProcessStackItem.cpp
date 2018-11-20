#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStackItem.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Device.h"

struct Vertex
{
    DirectX::XMFLOAT2 pos;
    DirectX::XMFLOAT2 uv;
};

const int NumVertex = 4;
Vertex s_quadVertexBuffer[NumVertex] =
{
    //  position    m_texCoord (nb. v was flipped in FullScreenEffect, i've unflipped it here, because vulkan is upside-down)
    { { -1, -1 },{ 0, 0 } },
    { { -1,  1 },{ 0, 1 } },
    { {  1, -1 },{ 1, 0 } },
    { {  1,  1 },{ 1, 1 } },
};

BuiltPassData::BuiltPassData(const PostProcess::PassData& passData, const char* passName)
    : m_passData(passData)
{
    strcpy_s(m_passName, passName);
}

void BuiltPassData::Attach(Device* device, const SwapChain& swapChain, const bool isFinal)
{
    // shaders

    ShaderCodeSetup vertSetup(ShaderType_Vert, m_passData.m_vertShaderName); // FullScreenEffect actually uses GenericUVVertex.hlsl (also takes float3, not 2 as you'd expect), but this will do
    ShaderCodeSetup fragSetup(ShaderType_Frag, m_passData.m_fragShaderName);

    std::shared_ptr<ShaderCode> vertShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertSetup));
    std::shared_ptr<ShaderCode> fragShaderCode = std::unique_ptr<ShaderCode>(device->Compile(fragSetup));

    // vertex layout

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
    std::shared_ptr<VertexLayout> vertexLayout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertShaderCode.get()));

    // vertex buffer

    struct Vertex
    {
        DirectX::XMFLOAT2 pos;
        DirectX::XMFLOAT2 uv;
    };

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("ppVB"), &s_quadVertexBuffer, (UINT)sizeof(Vertex), (UINT)NumVertex, vertexLayout.get(), false);

    // pipeline

    PipelineStateSetup pipelineStateSetup(
        vertShaderCode,
        fragShaderCode,
        vertexLayout,
        DeviceTopology_TriStrip);
    pipelineStateSetup.m_rasterization.m_cullMode = CullMode_Front; // my geometry is backfacing

    m_pipeline = device->CreatePipelineState(ResourceName("ppPipe"), pipelineStateSetup);

    // copy uniform pointer

    m_fragUniformData = m_passData.m_fragUniformData;

    // set passName, for subsequent passes to refer back to

    if (m_passData.m_output != "target")
        m_targetName = m_passData.m_output;
    else
        m_targetName = nullptr;

    // render pass

    RenderPassSetup renderPassSetup;
    m_renderPass = VulkanRenderPass::CreateRenderPass(ResourceName("TEMP"), renderPassSetup);

    // for now, just use the first input
    // TODO: process inputs properly, currently RenderPass::Attach() only takes one input

    VulkanRenderPass* inputPass = (m_renderPassInputs.size() > 0) ? m_renderPassInputs[0] : nullptr;

    // materials

    MaterialSetup matSetup;
    matSetup.m_name = m_passName;

    for (int swapIndex = 0; swapIndex < inputPass->GetNumSwapIndex(); ++swapIndex)
    {
        RenderPass::SwapIndexTextureSet& swapIndexTextureSet = inputPass->GetTargetTextures(swapIndex);

        for (int targetTextureIndex = 0; targetTextureIndex < swapIndexTextureSet.m_targetTextures.size(); ++targetTextureIndex)
        {
            Texture* targetTexture = swapIndexTextureSet.m_targetTextures[targetTextureIndex];

            char targetName[256];
            sprintf_s(targetName, "%s-tex%d-swap%d", m_passName, targetTextureIndex, swapIndex);
            matSetup.m_name = targetName;

            MaterialTextureSetup texSetup(targetTextureIndex);
            texSetup.m_existingTexture = targetTexture;

            matSetup.SetTexture(ShaderType_Frag, texSetup);

            m_materials.push_back(MaterialManager::Alloc(matSetup));
        }
    }

    // attach

    VkExtent2D extent = { m_passData.m_width, m_passData.m_height };
    m_renderPass->Attach(&gVulkan.m_logicalDevice, swapChain, extent, isFinal, inputPass);
}

void BuiltPassData::Detach()
{
    m_renderPass->Detach(&gVulkan.m_logicalDevice);

    for (Material* material : m_materials)
        MaterialManager::Free(material);

    m_materials.clear();

    delete m_vertexBuffer;
    delete m_pipeline;
    delete m_renderPass;
}

void BuiltPassData::Render(Device* device, const size_t swapIndex)
{
    device->BeginPass(m_renderPass);

    device->SetPipelineState(m_pipeline);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetMaterial(m_materials[swapIndex]);
    device->Draw(4, 0);

    device->EndPass(m_renderPass);
}
