#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStackItem.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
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

Pass::Pass(const PostProcess::PassSetup& passSetup)
    : m_name(passSetup.m_name)
    , m_flags(0)
    , m_vertShaderName(passSetup.m_vertShaderName)
    , m_fragShaderName(passSetup.m_fragShaderName)
    , m_vertUniformData(passSetup.m_vertUniformData)
    , m_fragUniformData(passSetup.m_fragUniformData)
    , m_blendMode(passSetup.m_blendMode)
    , m_vertexBuffer(nullptr)
    , m_pipeline(nullptr)
{
}

void Pass::Attach(Device* device, const SwapChain& swapChain)
{
    if (m_flags & Flag_IsMainPass)
    {
        m_vertUniformData = nullptr;
        m_fragUniformData = nullptr;
    }
    else
    {
        // shaders

        ShaderCodeSetup vertSetup(ShaderType_Vert, m_vertShaderName); // FullScreenEffect actually uses GenericUVVertex.hlsl (also takes float3, not 2 as you'd expect), but this will do
        ShaderCodeSetup fragSetup(ShaderType_Frag, m_fragShaderName);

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
        switch (m_blendMode)
        {
        case BlendMode_None:    break;
        case BlendMode_Add:     pipelineStateSetup.m_blend.AdditiveBlend = true; break;
        case BlendMode_Alpha:   pipelineStateSetup.m_blend.AlphaBlend = true; break;
        default:                assert(false); break;
        }

        m_pipeline = device->CreatePipelineState(ResourceName("ppPipe"), pipelineStateSetup);

        // copy uniform pointer

        m_vertUniformData = m_vertUniformData;
        m_fragUniformData = m_fragUniformData;

        // create Materials

        for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
        {
            MaterialSetup matSetup;

            char materialName[256];
            sprintf_s(materialName, "pass-%s-swap-%d", m_name.c_str(), swapIndex); // TODO: is this genuinely unique?
            matSetup.m_name = materialName;

            size_t textureIndex = 0;
            for (AttachmentRef& input : m_inputs)
            {
                MaterialTextureSetup texSetup((int)textureIndex);
                texSetup.m_existingTexture = input.m_attachment->m_textures[swapIndex];

                matSetup.SetTexture(ShaderType_Frag, texSetup);
            }

            if (m_vertUniformData)
                matSetup.AddConstantBuffer(MaterialUniformSlot_Effect, ShaderType_Vert, m_vertUniformData->m_data, m_vertUniformData->m_numBytes);

            if (m_fragUniformData)
                matSetup.AddConstantBuffer(MaterialUniformSlot_Effect, ShaderType_Frag, m_fragUniformData->m_data, m_fragUniformData->m_numBytes);

            m_materials.push_back(MaterialManager::Alloc(matSetup));
        }
    }

    // create RenderPassSetup

    RenderPassSetup renderPassSetup(m_name.c_str());
    renderPassSetup.m_depthStencil = false; // TODO:

    for (const AttachmentRef& attachmentRef : m_outputs)
    {
        const Attachment* attachment = attachmentRef.m_attachment;
        RenderPassSetup::Output output;

        output.m_name = attachment->m_name;
        output.m_blendMode = m_blendMode;

        switch (m_blendMode)
        {
        case BlendMode_None:
            output.m_loadOp = RenderPassSetup::LoadOp_DontCare;
            break;
        default:
            output.m_loadOp = RenderPassSetup::LoadOp_Load;
            break;
        }

        output.m_transitionToWrite = ((attachmentRef.m_flags & AttachmentRef::Flag_TransitionToWrite) != 0);
        output.m_renderTargetSwapTextures = attachment->m_textures;
        output.m_isPresent = ((m_flags & Pass::Flag_IsPresent) != 0);

        renderPassSetup.m_outputs.push_back(output);
    }

    for (const AttachmentRef& attachmentRef : m_inputs)
    {
        const Attachment* attachment = attachmentRef.m_attachment;
        RenderPassSetup::Input input;

        input.m_name = attachment->m_name;
        input.m_transitionToWrite = ((attachmentRef.m_flags & AttachmentRef::Flag_TransitionToWrite) != 0);
        input.m_swapTextures = attachment->m_textures;
        input.m_canBindAsInput = ((attachmentRef.m_flags & AttachmentRef::Flag_CanBindAsInput) != 0);

        renderPassSetup.m_inputs.push_back(input);
    }

    m_renderPass = new VulkanRenderPass(renderPassSetup, gVulkan.m_swapChain);


#if 0
    // set passName, for subsequent passes to refer back to

    if (m_passData.m_output != "target")
        m_targetName = m_passData.m_output;
    else
        m_targetName = nullptr;

    // render pass

    RenderPassSetup renderPassSetup;
    renderPassSetup.m_loadOp = m_passData.m_loadOp;

    char name[256];
    sprintf_s(name, "%s-%s", m_passName, m_passData.m_output);

    VkExtent2D extent = { m_passData.m_width, m_passData.m_height };

    // TODO: somehow get (optional) 'outputPass' textures into this and prevent Attach() overwriting them
    m_renderPass = VulkanRenderPass::CreateRenderPass(ResourceName(name), renderPassSetup, &extent);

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
            
            if (m_vertUniformData)
                matSetup.AddConstantBuffer(MaterialUniformSlot_Effect, ShaderType_Vert, m_vertUniformData->m_data, m_vertUniformData->m_numBytes);

            if (m_fragUniformData)
                matSetup.AddConstantBuffer(MaterialUniformSlot_Effect, ShaderType_Frag, m_fragUniformData->m_data, m_fragUniformData->m_numBytes);

            m_materials.push_back(MaterialManager::Alloc(matSetup));
        }
    }

    // attach

    m_renderPass->Attach(&gVulkan.m_logicalDevice, swapChain, extent, isFinal, inputPass, forcedOutputPass);
#endif
}

void Pass::Detach()
{
    //m_renderPass->Detach(&gVulkan.m_logicalDevice);

    for (Material* material : m_materials)
        MaterialManager::Free(material);

    m_materials.clear();

    delete m_vertexBuffer;
    delete m_pipeline;
    delete m_renderPass;
}

void Pass::UpdateUniformBuffers()
{
    if (m_vertUniformData && m_vertUniformData->m_dirty)
    {

    }
}

void Pass::Begin(Device* device)
{
    assert(m_renderPass);
    m_renderPass->Begin(gVulkan.m_acquiredImageIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);//device->BeginPass(m_renderPass);
}

void Pass::Render(Device* device, const size_t swapIndex)
{
    /* TODO: if it's a refOutput pass, transition the image from READ_ONLY_OPTIMAL to COLOR_ATTACHMENT_OPTIMAL
    if (!strcmp(m_passName, "bloom3"))
    {
        VulkanTexture* target = (VulkanTexture*)(m_renderPass->GetTargetTextures(swapIndex).m_targetTextures[0]);
        target->m_image.TransitionImageLayout(
            gVulkan.m_currCommandBuffer->Get(),
            1, target->m_image.m_format,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            VK_IMAGE_ASPECT_COLOR_BIT);
    }*/

    if (m_flags & Flag_IsMainPass)
        ; // main pass rendered elsewhere
    else
    {
        device->SetPipelineState(m_pipeline);
        device->SetVertexBuffer(m_vertexBuffer);
        device->SetMaterial(m_materials[swapIndex]);
        device->Draw(4, 0);
    }
}

void Pass::End(Device* device)
{
    m_renderPass->End(gVulkan.m_currCommandBuffer);//device->EndPass(m_renderPass);

    // manually trasition Attachments which we couldn't layout transition during the RenderPass
    // because we couldn't use them as input attachments due to size differences
    for (AttachmentRef& attachmentRef : m_inputs)
    {
        Attachment* attachment = attachmentRef.m_attachment;

        if ((attachmentRef.m_flags & AttachmentRef::Flag_TransitionToWrite) != 0 &&
            (attachmentRef.m_flags & AttachmentRef::Flag_CanBindAsInput)    == 0)
        {
            VulkanTexture* deviceTexture = (VulkanTexture*)attachment->m_textures[gVulkan.m_acquiredImageIndex];

            deviceTexture->m_image.TransitionImageLayout(
                gVulkan.m_currCommandBuffer->Get(),
                1, deviceTexture->m_image.m_format,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                VK_IMAGE_ASPECT_COLOR_BIT);
        }
    }
}