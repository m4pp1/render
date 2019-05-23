#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanBoneMatrices.h"

BoneMatrices* Device::CreateBoneMatrices(const ResourceName& debugName, const size_t num)
{
    return new VulkanBoneMatrices(debugName, num);
}

DirectX::XMMATRIX* Device::Map(BoneMatrices* matrices)
{
    return static_cast<VulkanBoneMatrices*>(matrices)->Map();
}

void Device::Unmap(BoneMatrices* matrices)
{
    static_cast<VulkanBoneMatrices*>(matrices)->Unmap();
}

void Device::SetBoneMatrices(BoneMatrices* matrices)
{
    static_cast<VulkanBoneMatrices*>(matrices)->Bind();
}
