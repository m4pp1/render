#include "stdafx.h"
#include "Feature/PostProcess/PostProcessStack.h"

#include "Feature/PostProcess/PostProcess.h"
#include "Tweak/Tweak.h"
#include "Texture/Texture.h"
#include "Device.h"

bool PostProcessStack::StackItem::Enabled(Device* device) const
{
    return m_enabled && m_effect->ShouldBeRendered(device);
}

PostProcessStack::PostProcessStack(Texture* backBuffer)
    :   m_backBuffer(backBuffer)
{
    m_stack.reserve(MaxStackSize);
}

PostProcessStack::~PostProcessStack()
{
    for (StackItemVector::const_iterator iter = m_stack.begin(); iter != m_stack.end(); ++iter)
    {
        delete iter->m_effect;
        delete iter->m_texture;
    }
}

void PostProcessStack::AddPostProcess(Device* device, PostProcess* effect, const bool enabled)
{
    assert(m_stack.size() < MaxStackSize); // when we reach stack size, we'll resize the array which will break the tweakable bools

    StackItem item;

    std::string inputName = effect->GetName();
    inputName.append("InputTexture");

    item.m_enabled = enabled;
    item.m_effect = effect;
    item.m_texture = device->CreateRenderTarget(
        ResourceName(inputName),
        device->GetWidth(),
        device->GetHeight(),
        effect->GetFormat());

    m_stack.push_back(item);

    #ifdef TWEAK_ENABLED
    std::string tweakName = "PostProc.";
    tweakName.append(effect->GetName());
    tweakName.append(".Enabled");
    tweakName.append(" (enable this pass)");

    StackItem& pushedItem = m_stack.back();
    RegisterBool(tweakName.c_str(), pushedItem.m_enabled);
    #endif
}

void PostProcessStack::SetPostProcessEnabled(PostProcess* effect, bool enabled)
{
    for(std::vector<StackItem>::iterator iter = m_stack.begin(); iter != m_stack.end(); ++iter)
    {
        if (iter->m_effect == effect)
        {
            iter->m_enabled = enabled;
            return;
        }
    }

    assert(false);
}

Texture* PostProcessStack::GetHead(Device* device)
{
    for (unsigned int i = 0; i < m_stack.size(); ++i)
    {
        if (m_stack[i].Enabled(device))
            return m_stack[i].m_texture;
    }

    return m_backBuffer;
}

void PostProcessStack::Render(Device* device)
{
    for (unsigned int i = 0; i < m_stack.size(); ++i)
    {
        StackItem& item = m_stack[i];

        if (item.Enabled(device))
        {
            Texture* source = item.m_texture;
            Texture* target = GetTargetFor(device, i);

            item.m_effect->Render(device, source, target);
        }
    }
}

Texture* PostProcessStack::GetTargetFor(Device* device, int stackItemIndex) const
{
    for (; stackItemIndex != m_stack.size() - 1; ++stackItemIndex)
    {
        const StackItem& nextStackItem = m_stack[stackItemIndex + 1];

        if (nextStackItem.Enabled(device))
            return nextStackItem.m_texture;
    }

    return m_backBuffer;
}
