#include "stdafx.h"
#include "Feature/PostProcess/PostProcessStack.h"

#include "Feature/PostProcess/PostProcess.h"
#include "Tweak/Tweak.h"
#include "Texture/Texture.h"
#include "Device.h"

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
        Device::RenderTargetFormat_BackBufferCompatible);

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

Texture* PostProcessStack::GetHead()
{
    for (unsigned int i = 0; i < m_stack.size(); ++i)
    {
        if (m_stack[i].m_enabled)
            return m_stack[i].m_texture;
    }

    return m_backBuffer;
}

void PostProcessStack::Render(Device* device)
{
    for (unsigned int i = 0; i < m_stack.size(); ++i)
    {
        StackItem& item = m_stack[i];

        if (item.m_enabled)
        {
            Texture* source = item.m_texture;
            Texture* target = GetTargetFor(i);

            item.m_effect->Render(device, source, target);
        }
    }
}

Texture* PostProcessStack::GetTargetFor(int stackItemIndex) const
{
    for (; stackItemIndex != m_stack.size() - 1; ++stackItemIndex)
    {
        const StackItem& nextStackItem = m_stack[stackItemIndex + 1];

        if (nextStackItem.m_enabled)
            return nextStackItem.m_texture;
    }

    return m_backBuffer;
}
