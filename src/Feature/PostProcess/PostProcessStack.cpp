#include "stdafx.h"
#include "Feature/PostProcess/PostProcessStack.h"

#include "Feature/PostProcess/PostProcess.h"
#include "Texture/Texture.h"
#include "Device.h"

PostProcessStack::PostProcessStack(Texture* backBuffer)
    :   m_backBuffer(backBuffer)
{
}

PostProcessStack::~PostProcessStack()
{
    for (StackItemVector::const_iterator iter = m_stack.begin(); iter != m_stack.end(); ++iter)
    {
        delete iter->m_effect;
        delete iter->m_texture;
    }
}

void PostProcessStack::AddPostProcess(Device* device, PostProcess* effect)
{
    StackItem item;

    std::string name = effect->GetName();
    name.append("InputTexture");

    item.m_effect = effect;
    item.m_texture = device->CreateRenderTarget(
        ResourceName(name), 
        device->GetWidth(), 
        device->GetHeight(), 
        Device::RenderTargetFormat_BackBufferCompatible);

    m_stack.push_back(item);
}

Texture* PostProcessStack::GetHead()
{
    if (m_stack.size())
        return m_stack[0].m_texture;

    return m_backBuffer;
}

void PostProcessStack::Render(Device* device)
{
    for (unsigned int i = 0; i < m_stack.size(); ++i)
    {
        StackItem& item = m_stack[i];
        Texture* source = item.m_texture;
        Texture* target;

        if (i == m_stack.size() - 1)
            target = m_backBuffer;
        else
            target = m_stack[i + 1].m_texture;

        item.m_effect->Render(device, source, target);
    }
}
