#include "stdafx.h"
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakSystem/TweakVar.h"
#include "Tweak/TweakWindow/TweakWindow.h"
#include "Tweak/TweakClass.h"
#include "DebugUtil/Log.h"

TweakSystem TweakSystem::g_tweak;

TweakSystem::TweakSystem()
    :   m_tweakWindow(NULL)
{
}

TweakSystem::~TweakSystem()
{
}

void TweakSystem::SetTweakWindow(TweakWindow* tweakWindow)
{
    m_tweakWindow = tweakWindow;
}

void TweakSystem::Poll()
{
    for (std::vector<TweakBase*>::iterator iter = m_registered.begin(); iter != m_registered.end(); ++iter)
    {
        TweakBase* base = *iter;

        if (base->PollForChanges())
        {
            m_tweakWindow->NotifyChangedExternally(base);
        }
    }
}

void TweakSystem::RegisterVar(TweakBase* var, const char* name)
{
    std::vector<TweakBase*>::iterator iter = std::find(m_registered.begin(), m_registered.end(), var);
    assert(iter == m_registered.end());

    m_registered.push_back(var);

    // TODO: also tell TweakWindow (and other GlobalListeners)
    assert(m_tweakWindow); // for now. ultimately we could update it once we get SetTweakWindow()
    m_tweakWindow->Register(var);
}

void TweakSystem::UnregisterVar(TweakBase* var)
{
    std::vector<TweakBase*>::iterator iter = std::find(m_registered.begin(), m_registered.end(), var);
    assert(iter != m_registered.end());
    
    m_registered.erase(iter);

    // TODO: also tell TweakWindow (and other GlobalListeners)
    assert(m_tweakWindow); // for now. ultimately we could update it once we get SetTweakWindow()
    m_tweakWindow->Unregister(var);
}

void TweakSystem::Dump()
{
    for (std::vector<TweakBase*>::const_iterator iter = m_registered.begin(); iter != m_registered.end(); ++iter)
    {
        TweakBase* var = *iter;
        const char* name = var->m_name.c_str();

        Log("%s (type: %d)\n", name, var->GetType());
    }
}
