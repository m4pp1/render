#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/DebugUtil/Locators.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/DebugUtil/Line.h"
#include "RenderAPI/Core/DebugUtil/Sphere.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/DeviceOptions.h"

#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"
#include "RenderAPI/Vulkan/Abstractions/CommandPool.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Abstractions/Image.h"
#include "RenderAPI/Vulkan/Derived/VulkanRenderPass.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipeline.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"
#include "RenderAPI/Vulkan/Derived/VulkanTexture.h"
#include "RenderAPI/Vulkan/Derived/VulkanPotato.h"
#include "RenderAPI/Vulkan/VulkanAttachable.h"

#include "Renderer/Resources/Resources.h" // DEP_TODO: 
#include "System/FileSystem.h"

// temp: for PostProcessShader
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"

//#define SINGLE_PASS

#pragma comment(lib, "vulkan-1.lib")

Vulkan gVulkan;

//#ifdef SINGLE_PASS
//VulkanRenderPass*   gPassSingle;
//#else
//VulkanRenderPass*   gPassMain;
//VulkanRenderPass*   gPassResolve;
//#endif

// ref: FullScreenEffect.cpp, Mesh.cpp, PSKLoader.cpp
class CopyPostProcess : public VulkanPostProcess
{
public:
    CopyPostProcess(Device* device/*, VulkanRenderPass* outputPass*/)
    {
        RenderPassSetup setup;
        m_renderPass = VulkanRenderPass::CreateRenderPass(ResourceName("copyRP"), setup);

        // shaders

        ShaderCodeSetup vertexSetup(ShaderType_Vert, "CopyVertex.hlsl"); // FullScreenEffect actually uses GenericUVVertex.hlsl (also takes float3, not 2 as you'd expect), but this will do
        ShaderCodeSetup pixelSetup(ShaderType_Frag, "CopyPixel.hlsl");

        std::shared_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::shared_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

        // vertex layout

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        std::shared_ptr<VertexLayout> vertexLayout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        // vertex buffer

        struct Vertex
        {
            glm::vec2 pos;
            glm::vec2 uv;
        };

        const int NumVertex = 4;
        Vertex quadVertexBuffer[NumVertex] =
        {
            //  position    m_texCoord (nb. v was flipped in FullScreenEffect, i've unflipped it here, because vulkan is upside-down)
            { {-1, -1},     {0, 0} },
            { {-1,  1},     {0, 1} },
            { { 1, -1},     {1, 0} },
            { { 1,  1},     {1, 1} },
        };

        m_vertexBuffer = device->CreateVertexBuffer(ResourceName("ppVB"), &quadVertexBuffer, (UINT)sizeof(Vertex), (UINT)NumVertex, vertexLayout.get(), false);

        // pipeline

        PipelineStateSetup pipelineStateSetup(
            vertexShaderCode,
            pixelShaderCode,
            vertexLayout,
            DeviceTopology_TriStrip);
        pipelineStateSetup.m_rasterization.m_cullMode = CullMode_Front; // my geometry is backfacing

        //gVulkan.m_tempRenderPass = outputPass->GetVkRenderPass(); << not required, pipeline is lazy-created
        m_pipeline = gVulkan.g_device->CreatePipelineState(ResourceName("ppPipe"), pipelineStateSetup);
        //gVulkan.m_tempRenderPass = nullptr;
    }

    ~CopyPostProcess()
    {
        delete m_pipeline;
        delete m_vertexBuffer;
    }

    void Attach(const SwapChain& swapChain, const bool isFinal, VulkanRenderPass* inputPass)
    {
        // materials

        MaterialSetup matSetup;
        matSetup.m_name = "PostProc";

        for (int swapIndex = 0; swapIndex < swapChain.GetNum(); ++swapIndex)
        {
            RenderPass::SwapIndexTextureSet& swapIndexTextureSet = inputPass->GetTargetTextures(swapIndex);

            for(int targetTextureIndex = 0; targetTextureIndex < swapIndexTextureSet.m_targetTextures.size(); ++targetTextureIndex)
            {
                Texture* targetTexture = swapIndexTextureSet.m_targetTextures[targetTextureIndex];
                matSetup.m_name.append("I"); // shonky way to make each swapIndex's material have a unique name

                MaterialTextureSetup texSetup(targetTextureIndex);
                texSetup.m_existingTexture = targetTexture;

                matSetup.SetTexture(ShaderType_Frag, texSetup);

                m_materials.push_back(MaterialManager::Alloc(matSetup));
            }
        }
        
        //
        m_renderPass->Attach(&gVulkan.m_logicalDevice, swapChain, isFinal, inputPass);
    }

    void Detach()
    {
        m_renderPass->Detach(&gVulkan.m_logicalDevice);

        for(Material* material : m_materials)
            MaterialManager::Free(material);

        m_materials.clear();
    }

    void Render(Device* device, const uint32_t swapIndex)
    {
        m_renderPass->Begin(swapIndex, gVulkan.m_swapChain.GetExtent(), gVulkan.m_currCommandBuffer);

        device->SetPipelineState(m_pipeline);
        device->SetVertexBuffer(m_vertexBuffer);
        device->SetMaterial(m_materials[swapIndex]);
        device->Draw(4, 0);

        m_renderPass->End(gVulkan.m_currCommandBuffer);
    }

    VertexBuffer* m_vertexBuffer;

    // recreated with attach
    std::vector<Material*> m_materials; // new pattern: add [s] on the end of vectors?
    PipelineState* m_pipeline;
};

void HACK_AddPostProcess(Potato* potato)
{
    gVulkan.HACK_AddPostProcess(potato);
}

void Vulkan::Init(HWND hWnd)
{
    m_hWnd = hWnd;
    m_isRecording = false;
    //m_tempRenderPass = nullptr;
    //m_postProcess = nullptr;
    m_attached = false;

    m_windowSurface.Init(&m_instance, hWnd);
    m_foundPhysicalDevice = PhysicalDevice::Find(m_instance.Get(), m_windowSurface.Get());
    m_logicalDevice.Init(gVulkan.m_foundPhysicalDevice, &m_windowSurface, m_instance.ValidationLayersEnabled());
    m_swapChain.Init(m_foundPhysicalDevice, &m_logicalDevice, &m_windowSurface);

    m_mainCommandPool = new CommandPool(&gVulkan.m_logicalDevice, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandPool = new CommandPool(&gVulkan.m_logicalDevice, VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);
    m_tempCommandBuffer = new CommandBuffer(gVulkan.m_logicalDevice.GetDevice(), m_tempCommandPool->Get());

    InitDescriptorSetLayout();
    InitGlobalPipelineLayout();

    m_swapChain.InitSwapChain();
//#ifdef SINGLE_PASS
//    {
//        RenderPassSetup pass;
//        pass.m_finalPass = true;
//        gPassSingle = (VulkanRenderPass*)g_device->CreateRenderPass(ResourceName("SinglePass"), pass);
//        gPassSingle->m_targetsSwapChain = true;
//    }
//    Device::s_mainPass = gPassSingle;
//#else
//    {
//        RenderPassSetup pass;
//        gPassMain = (VulkanRenderPass*)g_device->CreateRenderPass(ResourceName("MainPass"), pass);
//    }
//    {
//        RenderPassSetup pass;
//        pass.m_finalPass = true;
//        pass.m_depthStencil = false;
//        pass.m_inputPass = gPassMain;
//        gPassResolve = (VulkanRenderPass*)g_device->CreateRenderPass(ResourceName("ResolvePass"), pass);
//        gPassResolve->m_targetsSwapChain = true;
//    }
//    Device::s_mainPass = gPassMain;
//#endif
    //Attach();
    InitUniformBuffers();
    InitDescriptorPool();
    InitDescriptorSets();
    InitCommandBuffers();

    MarkerInit();
}

void Vulkan::PostInit()
{
//#ifdef SINGLE_PASS
//#else
//    m_postProcess = new PostProcessShader(g_device, gPassResolve);
//    m_postProcess->Attach(m_swapChain, gPassMain);
//#endif
}

void Vulkan::Wait()
{
    vkDeviceWaitIdle(gVulkan.m_logicalDevice.GetDevice());
}

void Vulkan::PreDone()
{
//#ifdef SINGLE_PASS
//#else
//    m_postProcess->Detach();
//#endif
//    delete m_postProcess;
//    m_postProcess = nullptr;
}

void Vulkan::Done()
{
    assert(!m_attached);//Detach();
    gVulkan.m_swapChain.DoneSwapChain();

//#ifdef SINGLE_PASS
//    delete gPassSingle;
//#else
//    delete gPassMain;
//    delete gPassResolve;
//#endif

    DoneGlobalPipelineLayout();
    DoneDescriptorSetLayout();
    DoneDescriptorSets();
    DoneDescriptorPool();
    DoneUniformBuffers();
    delete m_tempCommandBuffer;
    delete m_tempCommandPool;
    delete m_mainCommandPool;

    m_swapChain.Done();
    m_logicalDevice.Done();
    m_windowSurface.Done();
}

void Vulkan::RecreateSwapChain()
{
#if 0 // idle while width|height is zero, this is impractical for me as i can't tick the wndproc
    SwapChainSupport swapChainSupport(m_foundPhysicalDevice, m_windowSurface);
    VkExtent2D extent = swapChainSupport.ChooseSwapExtent(m_hWnd);
    while (!extent.width || !extent.height)
    {

    }
#endif

    DoneCommandBuffers();
    Detach();

    Attach();
    InitCommandBuffers();
}

void Vulkan::RegisterAttachable(VulkanAttachable* attachable)
{
    m_attachables.push_back(attachable);

    if (m_attached)
        attachable->Attached(&m_logicalDevice, m_swapChain);
}

void Vulkan::UnregisterAttachable(VulkanAttachable* attachable)
{
    std::vector<VulkanAttachable*>::iterator iter = std::find(m_attachables.begin(), m_attachables.end(), attachable);
    assert(iter != m_attachables.end());
    m_attachables.erase(iter);
}

void Vulkan::Attach()
{
    m_swapChain.InitSwapChain(); // on first call, we will have already done this, so it's a reattach too
    for (VulkanAttachable* attachable : m_attachables)
        attachable->Attached(&m_logicalDevice, m_swapChain);
    //VulkanRenderPass::StaticAttach(&m_logicalDevice, m_swapChain);

//#ifdef SINGLE_PASS
//#else
//    // Attach() is initially called before m_postProcess can be created (as m_postProcess needs InitDescriptorSets(), which cannot be run until we have a swapchain)
//    if (m_postProcess)
//        m_postProcess->Attach(m_swapChain, gPassMain);
//#endif

    m_attached = true;
}

void Vulkan::Detach()
{
    vkDeviceWaitIdle(gVulkan.GetVkDevice());

//#ifdef SINGLE_PASS
//#else
//    if (m_postProcess)
//        m_postProcess->Detach();
//#endif
    for (VulkanAttachable* attachable : m_attachables)
        attachable->Detached(&m_logicalDevice);
    //VulkanRenderPass::StaticDetach(&m_logicalDevice);

    VulkanRenderPass::StaticDestroyVkRenderPasses();
    VulkanPipelineState::StaticInvalidatePipelines();

    // *don't* call DoneSwapChain(), the swap chain will be reused in InitSwapChain() if this is a reattach event

    m_attached = false;
}

/*VkRenderPass Vulkan::GetCurrentRenderPass()
{
    //if (m_tempRenderPass)
    //    return m_tempRenderPass;

//#ifdef SINGLE_PASS
//    return gPassSingle->GetVkRenderPass();
//#else
//    return gPassMain->GetVkRenderPass();
//#endif
    return VulkanPotato::GetMainVkRenderPass();
}*/

// tbh, probably we want to manually call Attach() externally, *then* do this
// probably also AddPostProcess should 
void Vulkan::HACK_AddPostProcess(Potato* potato)
{
    VulkanPotato* devicePotato = (VulkanPotato*)potato;
    VulkanPostProcess* copy = new CopyPostProcess(g_device);
    devicePotato->AddPostProcess(copy);
}

//
// DescriptorSetLayout: effectively part of of GraphicsPipeline, describing its descriptor inputs.
// however, it's also used as input to the DescriptorSet
//

void Vulkan::InitDescriptorSetLayout()
{
    // DescriptorSet_Global
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_VertGlobalUniforms,   1, VkShaderStageFlagBits(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT));
        bindings.AddUniformBuffers(GlobalDescriptorSetBinding_ObjectMatrixUniforms, 1, VK_SHADER_STAGE_VERTEX_BIT);

        m_descriptorSetLayout[DescriptorSet_Global].Init(GetVkDevice(), bindings);
    }

    // DescriptorSet_Material
    // the intention is that m_materialDescriptorSetLayout is compatible with all material types
    // so this holds the maximum amount of bindings we could ever need
    {
        DescriptorSetLayout::Bindings bindings;

        for (size_t i = 0; i < MaxMaterialSamplers_Vert; ++i)
            bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT);

        for(size_t i = 0; i < MaxMaterialSamplers_Frag; ++i)
            bindings.AddSamplerLayouts(MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Vert; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_VERTEX_BIT);

        for (size_t i = 0; i < MaxMaterialUniformBuffers_Frag; ++i)
            bindings.AddUniformBuffers(MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + (int)i, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        m_descriptorSetLayout[DescriptorSet_Material].Init(GetVkDevice(), bindings);
    }

    // DescriptorSet_Lighting
    {
        DescriptorSetLayout::Bindings bindings;

        bindings.AddUniformBuffers(LightingDescriptorSetBinding_LightingUniforms, 1, VK_SHADER_STAGE_FRAGMENT_BIT);

        m_descriptorSetLayout[DescriptorSet_Lighting].Init(GetVkDevice(), bindings);
    }
}

void Vulkan::DoneDescriptorSetLayout()
{
    for(size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorSetLayout[i].Done(GetVkDevice());
}

//
// UniformBuffers: largely recycling Buffer here.
// note: 
// - we've chosen HOST_VISIBLE which is slow, but i guess easier to map.
// - we /may/ be better off avoiding this, and writing via staging & command buffer instead
// - or vkCmdUpdateBuffers() "The source data is copied from the user pointer to the command buffer when the command is called"
//   but "is only allowed outside of a render pass"
// - or using push constants, which seem to have limited size
//

void Vulkan::InitUniformBuffers()
{
    size_t numSwapIndex = m_swapChain.GetNum();

    m_vertGlobalUniformChain.Init(&m_logicalDevice, numSwapIndex);
    m_lightingGlobalUniformChain.Init(&m_logicalDevice, numSwapIndex);
    static_assert(sizeof(PerObjectData) * MaxObjectsPerScene <= 65536, "exceeded UBO size, consider SSBO or adjust constants");
    m_objectMatrixUniforms.Init(&m_logicalDevice, numSwapIndex, sizeof(PerObjectData) * MaxObjectsPerScene);
}

void Vulkan::DoneUniformBuffers()
{
    m_vertGlobalUniformChain.Done(&m_logicalDevice);
    m_lightingGlobalUniformChain.Done(&m_logicalDevice);
    m_objectMatrixUniforms.Done(&m_logicalDevice);
}

//
// DescriptorPool (to hold our descriptors)
// https://github.com/SaschaWillems/Vulkan/blob/master/examples/triangle/triangle.cpp suggests we can get away with a single descriptor pool
// to "tell the API the number of max. requested descriptors per type", which sounds less annoying.
//

void Vulkan::InitDescriptorPool()
{
    size_t numSwapIndex = m_swapChain.GetNum();

    // DescriptorSet_Global
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(num_GlobalDescriptorSetBinding);

        m_descriptorPool[DescriptorSet_Global].Init(GetVkDevice(), poolSizes, numSwapIndex * 1);
    }

    // DescriptorSet_Material
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(MaxMaterials * MaxMaterialUniformBuffers_Total);    // per material: MaxMaterialUniformBuffers_Total uniform buffers (*numSwapImage?)
        poolSizes.AddSamplerLayouts(MaxMaterials * MaxMaterialSamplers_Total);          // per material: MaxMaterialSamplers_Total samplers

        m_descriptorPool[DescriptorSet_Material].Init(GetVkDevice(), poolSizes, numSwapIndex * MaxMaterials);
    }

    // DescriptorSet_Lighting
    {
        DescriptorPool::PoolSizes poolSizes(numSwapIndex);
        poolSizes.AddUniformBuffers(num_LightingDescriptorSetBinding);

        m_descriptorPool[DescriptorSet_Lighting].Init(GetVkDevice(), poolSizes, numSwapIndex * 1);
    }
}

void Vulkan::DoneDescriptorPool()
{
    for (size_t i = 0; i < num_DescriptorSet; ++i)
        m_descriptorPool[i].Done(GetVkDevice());
}

//
// DescriptorSets (nb. freed with descriptor pool)
// these are all the 'uniform + texture' inputs to a GraphicsPipeline
//

void Vulkan::InitDescriptorSets()
{
    VkDevice vkLogicalDevice = GetVkDevice();
    size_t numSwapImages = m_swapChain.GetNum();

    // DescriptorSet_Global
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Global;
        DescriptorSetChain& descriptorSetChain = m_globalDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_vertGlobalUniformChain.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_VertGlobalUniforms, i);
            m_objectMatrixUniforms.AddDescriptorWrite(descriptorWrites, GlobalDescriptorSetBinding_ObjectMatrixUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites);
        }
    }

    // DescriptorSet_Material is handled in VulkanMaterial.h

    // DescriptorSet_Lighting
    // - for each swapImage: bind in each uniform buffer at its appropriate index
    {
        DescriptorSets descriptorSetIndex = DescriptorSet_Lighting;
        DescriptorSetChain& descriptorSetChain = m_lightingDescriptorSetChain;

        descriptorSetChain.Init(vkLogicalDevice, m_descriptorSetLayout[descriptorSetIndex].Get(), m_descriptorPool[descriptorSetIndex].Get(), numSwapImages);

        for (size_t i = 0; i < numSwapImages; i++)
        {
            DescriptorSetChain::DescriptorWrites descriptorWrites(descriptorSetChain.m_descriptorSets[i]);
            m_lightingGlobalUniformChain.AddDescriptorWrite(descriptorWrites, LightingDescriptorSetBinding_LightingUniforms, i);

            descriptorSetChain.Write(vkLogicalDevice, descriptorWrites);
        }
    }
}

void Vulkan::DoneDescriptorSets()
{
}

//
// all GraphicsPipelines need to have an associated PipelineLayout,
// this describes the descriptor layouts used by the pipeline.
// 
// for an easy life i'll just make one PipelineLayout with enough space to cover
// - some global data
// - some per-material data
// - some push constants
// and use it for everything
//

void Vulkan::InitGlobalPipelineLayout()
{
    std::array<VkDescriptorSetLayout, num_DescriptorSet> setLayouts =
    {
        m_descriptorSetLayout[DescriptorSet_Global].Get(),
        m_descriptorSetLayout[DescriptorSet_Material].Get(),
        m_descriptorSetLayout[DescriptorSet_Lighting].Get(),
    };
    for (int i = 0; i < num_DescriptorSet; ++i)
        assert(setLayouts[i]);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo = {};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = (uint32_t)setLayouts.size();
    pipelineLayoutInfo.pSetLayouts = setLayouts.data();

    // pushConstants: these are reset per pass and seem to be for high-frequency (eg. per model) change data
    // we get a guaranteed minimum 128 bytes (so i'd thought fade, but possibly model matrix too)
    std::array<VkPushConstantRange, 1> ranges =
    {
        {
            PushConstantsStageMask,
            0,
            sizeof(PushConstants)
        }
    };
    pipelineLayoutInfo.pushConstantRangeCount = (uint32_t)ranges.size();
    pipelineLayoutInfo.pPushConstantRanges = ranges.data();

    VkResult result = vkCreatePipelineLayout(GetVkDevice(), &pipelineLayoutInfo, nullptr, &m_globalPipelineLayout);
    assert(result == VK_SUCCESS);
}

void Vulkan::DoneGlobalPipelineLayout()
{
    vkDestroyPipelineLayout(GetVkDevice(), m_globalPipelineLayout, nullptr);
}

//
// CommandBuffer (these reference a VkFrameBuffer, so we need multiple ones)
//

void Vulkan::InitCommandBuffers()
{
    m_swapChain.InitCommandBuffers(m_mainCommandPool);
}

void Vulkan::DoneCommandBuffers()
{
    m_swapChain.DoneCommandBuffers();
}

void Vulkan::BeginFrame(CommandBuffer* commandBuffer)
{
    m_isRecording = true;

    MatrixBeginFrame(commandBuffer);

    commandBuffer->Begin(false);

    VkViewport viewport;
    viewport = {};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width =  (float)m_swapChain.GetExtent().width;
    viewport.height = (float)m_swapChain.GetExtent().height;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer->Get(), 0, 1, &viewport);

    VkRect2D scissor;
    scissor = {}; // nb. we can override scissor (for deferred lighting), and some other pipeline properties
    scissor.offset = { 0, 0 };
    scissor.extent = m_swapChain.GetExtent();
    vkCmdSetScissor(commandBuffer->Get(), 0, 1, &scissor);

    /* need to override to post-process framebuffer
    if (!gIsSinglePass)
        vkFrameBuffer = ;*/

    // client needs to start a pass, eg. with BeginPass(s_mainPass) << now: something with Potato
}

void Vulkan::EndFrame(CommandBuffer* commandBuffer)
{
//#ifdef SINGLE_PASS
//#else
//    {
//        // technically
//        // - the clear in gPassResolve is redundant
//        // - for basic post-processing you can roll it into a subpass and save some bandwidth
//        g_device->BeginPass(gPassResolve);
//        m_postProcess->Render(g_device, m_acquiredImageIndex);
//        g_device->EndPass(gPassResolve);
//    }
//#endif

    MatrixEndFrame(commandBuffer);

    commandBuffer->End();

    m_isRecording = false;
}

//
// Draw
//

void Vulkan::BeginFrame()
{
    VkResult result;

    // cpu/gpu sync
    m_swapChain.Sync();

    // get an image from the swap chain
    uint32_t imageIndex;
    result = m_swapChain.Acquire(imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        RecreateSwapChain();
        return;
    }
    else
        assert(result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR);

    CommandBuffer* commandBuffer = m_swapChain.GetCommandBuffers()[imageIndex];

    // save for Present()
    m_acquiredImageIndex = imageIndex;
    m_currCommandBuffer = commandBuffer;

    // slightly gratuitous but avoids figuring out which materials are in the scene in advance
    for (VulkanMaterial* material : m_allMaterials)
        material->UploadIfDirty(&m_logicalDevice, imageIndex);

    BeginFrame(commandBuffer);
}

void Vulkan::Present(bool isQuitting)
{
    EndFrame(m_currCommandBuffer);

    if (isQuitting)
        return; // abort before the submit, it'll just fail anyway

    VkResult result = m_swapChain.Submit(m_acquiredImageIndex, m_currCommandBuffer->Get());

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_frameBufferResized)
    {
        m_frameBufferResized = false;
        RecreateSwapChain();
    }
    else
        assert(result == VK_SUCCESS);

    m_swapChain.NextFrame();

    m_currCommandBuffer = nullptr;
}

//
// Matrix
//

void Vulkan::MatrixBeginFrame(CommandBuffer* commandBuffer)
{
    m_nextObjectIndex = 0;

    // we have a separate uniform buffer per swap image, so we can safely modify it
    m_mappedObjectData = (PerObjectData*)m_objectMatrixUniforms.MapStagingBuffer(&m_logicalDevice);
}

void Vulkan::MatrixEndFrame(CommandBuffer* commandBuffer)
{
    m_objectMatrixUniforms.UnmapStagingBuffer(&m_logicalDevice);
    // explicitly immediately upload the current contents of the cb to the uniform buffer
    // as we will change it on subsequent frames
    m_objectMatrixUniforms.CopyStagingToLive(&m_logicalDevice, m_tempCommandBuffer, m_acquiredImageIndex, true);

    m_mappedObjectData = nullptr;
}

//
// Debug Markers
//

void Vulkan::MarkerInit()
{
    VkDevice vkDevice = GetVkDevice();
    m_markerBeginFunc = (PFN_vkCmdDebugMarkerBeginEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerBeginEXT");
    m_markerEndFunc = (PFN_vkCmdDebugMarkerEndEXT)vkGetDeviceProcAddr(vkDevice, "vkCmdDebugMarkerEndEXT");
}

void Vulkan::MarkerBegin(const char* text)
{
    if (m_markerBeginFunc)
    {
        VkDebugMarkerMarkerInfoEXT markerInfo = {}; // conveniently initialises color to 0 'ignored'
        markerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_MARKER_MARKER_INFO_EXT;
        markerInfo.pMarkerName = text;

        m_markerBeginFunc(m_currCommandBuffer->Get(), &markerInfo);
    }
}

void Vulkan::MarkerEnd()
{
    if (m_markerEndFunc)
    {
        m_markerEndFunc(m_currCommandBuffer->Get());
    }
}

//
//
//

void Vulkan::RecreateTexture(VulkanTexture* existingTexture, uint32_t newWidth, uint32_t newHeight)
{
    VulkanTexture* dummyTexture = nullptr;

    switch (existingTexture->GetType())
    {
    case Texture::DepthBuffer:
        dummyTexture = (VulkanTexture*)gVulkan.g_device->CreateDepthBuffer(ResourceName("dummy"), newWidth, newHeight);
        break;
    case Texture::RenderTarget:
        dummyTexture = (VulkanTexture*)gVulkan.g_device->CreateRenderTarget(ResourceName("dummy"), newWidth, newHeight, existingTexture->m_renderTargetFormat);
        break;
    default:
        assert(false);
    }

    existingTexture->InternalResize(newWidth, newHeight);
    existingTexture->m_image = dummyTexture->m_image;
    existingTexture->m_imageView = dummyTexture->m_imageView;

    dummyTexture->InternalClear(&gVulkan.m_logicalDevice, false);
    delete dummyTexture;
}
