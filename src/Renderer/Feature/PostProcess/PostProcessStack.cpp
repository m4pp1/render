#include "stdafx.h"
#include "Renderer/Feature/PostProcess/PostProcessStack.h"

#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"
#include "Tweak/Tweak.h"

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
        TextureManager::Free(iter->m_texture);
    }
}

void PostProcessStack::AddPostProcess(Device* device, PostProcess* effect, const int flags, const int forcedIndex)
{
    assert(m_stack.size() < MaxStackSize); // when we reach stack size, we'll resize the array which will break the tweakable bools

    StackItem item;

    std::string inputName = effect->GetName();
    inputName.append("InputTexture");

    effect->m_enabled = ((flags & Flag_StartDisabled) == 0);
    item.m_effect = effect;
    item.m_texture = device->CreateRenderTarget(
        ResourceName(inputName),
        device->GetWidth(),
        device->GetHeight(),
        1,
        effect->GetFormat());

    if (forcedIndex != -1)
    {
        StackItemVector::iterator iter = m_stack.begin();
        for (int i = 0; i < forcedIndex; ++i)
        {
            assert(iter != m_stack.end());
            ++iter;
        }

		m_stack.insert(iter, item);
    }
    else
		m_stack.push_back(item);

    #ifdef TWEAK_ENABLED
    if ((flags & Flag_NoTweakGroup) == 0)
    {
        std::string tweakName = "PostProc.";
        tweakName.append(effect->GetName());
        tweakName.append(".Enabled");
        tweakName.append(" (enable this pass)");

        StackItem& pushedItem = m_stack.back();
        RegisterBool(tweakName.c_str(), effect->m_enabled);
    }
    #endif
}

void PostProcessStack::RemovePostProcess(Device* device, PostProcess* effect)
{
	StackItemVector::iterator iter = FindEffect(effect);
	assertm(iter != m_stack.end(), "effect not found");
	m_stack.erase(iter);
}

void PostProcessStack::SetPostProcessEnabled(PostProcess* effect, bool enabled)
{
	StackItemVector::iterator iter = FindEffect(effect);
	assertm(iter != m_stack.end(), "effect not found");
	effect->m_enabled = enabled;
}

PostProcessStack::StackItemVector::iterator PostProcessStack::FindEffect(PostProcess* effect)
{
    for(std::vector<StackItem>::iterator iter = m_stack.begin(); iter != m_stack.end(); ++iter)
    {
        if (iter->m_effect == effect)
        {
			return iter;
        }
    }

	return m_stack.end();
}

Texture* PostProcessStack::GetHead(Device* device)
{
    for (unsigned int i = 0; i < m_stack.size(); ++i)
    {
        if (m_stack[i].m_effect->ShouldBeRendered(device))
            return m_stack[i].m_texture;
    }

    return m_backBuffer;
}

void PostProcessStack::Render(Device* device)
{
    ScopedDebugEvent scope(device, "Post processing");

    for (unsigned int i = 0; i < m_stack.size(); ++i)
    {
        StackItem& item = m_stack[i];

        if (item.m_effect->ShouldBeRendered(device))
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

        if (nextStackItem.m_effect->ShouldBeRendered(device))
            return nextStackItem.m_texture;
    }

    return m_backBuffer;
}
