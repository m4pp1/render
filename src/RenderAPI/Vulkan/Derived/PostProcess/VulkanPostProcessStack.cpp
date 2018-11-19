#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/PostProcess/VulkanPostProcessStack.h"

VulkanPostProcessStack::VulkanPostProcessStack()
    : m_nextPostProcessIndex(0)
{
}

VulkanPostProcessStack::~VulkanPostProcessStack()
{
    for (PostProcess* postProcess : m_postProcess)
        delete postProcess;
}

void VulkanPostProcessStack::Add(PostProcess* postProcess)
{
    std::vector<PostProcess::PassData> passDatas;
    postProcess->GatherPassData(passDatas);

    bool foundOutput = false;
    for (const PostProcess::PassData& passData : passDatas)
    {
        if (passData.m_isOutput)
            foundOutput = true;

        BuiltPassData builtPassData;
        builtPassData.m_passData = passData;
        builtPassData.m_postProcessIndex = m_nextPostProcessIndex;
        m_builtPassDatas.push_back(builtPassData);
    }

    m_nextPostProcessIndex++;

    m_postProcess.push_back(postProcess);
}

void VulkanPostProcessStack::Attach(VulkanRenderPass* prevPass, const SwapChain& swapChain, const bool isMainPass)
{
    int currentPassIndex = -1;

    for (size_t i = 0; i < m_builtPassDatas.size(); ++i)
    {
        BuiltPassData& builtPassData = m_builtPassDatas[i];
        bool isFinal = isMainPass && (i == m_builtPassDatas.size() - 1);

        bool isNewPass = (builtPassData.m_postProcessIndex != currentPassIndex);
        currentPassIndex = builtPassData.m_postProcessIndex;

        builtPassData.m_renderPassInputs.clear();
        for (const char* inputName : builtPassData.m_passData.m_inputs)
        {
            VulkanRenderPass* inputPass;

            if (!strcmp(inputName, "source"))
                inputPass = prevPass;
            else
                inputPass = Find(inputName, i)->m_renderPass;

            builtPassData.m_renderPassInputs.push_back(inputPass);
        }

        builtPassData.Attach(gVulkan.g_device, swapChain, isFinal);

        if (builtPassData.m_passData.m_isOutput)
            prevPass = builtPassData.m_renderPass;
    }
}

void VulkanPostProcessStack::Detach()
{
    for (BuiltPassData& builtPassData : m_builtPassDatas)
        builtPassData.Detach();
}

void VulkanPostProcessStack::Render(Device* device, const size_t swapIndex)
{
    for (BuiltPassData& builtPassData : m_builtPassDatas)
        builtPassData.Render(device, swapIndex);
}

BuiltPassData* VulkanPostProcessStack::Find(const char* name, size_t abortIndex)
{
    for (size_t index = 0; index < abortIndex; ++index)
        if (m_builtPassDatas[index].m_passName == name)
            return &m_builtPassDatas[index];

    assertm(false, "pass not found before us");
    return nullptr;
}