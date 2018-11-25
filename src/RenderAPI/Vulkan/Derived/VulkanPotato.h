#include "stdafx.h"
#include "RenderAPI/Base/Pass/Potato.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"

class Device;
class PostProcess;
class VulkanRenderPass;
class VulkanPostProcessStack;
struct Pass;

class VulkanPotato : public Potato
{
public:
    VulkanPotato(const ResourceName& name, const bool isMain);
    ~VulkanPotato();

    static void StaticAttach();
    static void StaticDetach();

    void AddPostProcess(PostProcess* postProcess); // to end

    void Begin();
    void PostProcessAndEnd();

private:
    virtual void Attached();
    virtual void Detached();

private:
    static std::vector<VulkanPotato*> s_allPotatos;

    std::string m_name;
    VulkanPostProcessStack* m_postProcessStack;
    Pass* m_mainPass;
    bool m_isMain;
    bool m_attached;
};
