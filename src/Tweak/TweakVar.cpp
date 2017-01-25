#include "stdafx.h"
#include "Tweak/TweakVar.h"
#include "Tweak/TweakClass.h"

void TweakBase::NotifyChangedByTweakSystem()
{
    m_owner->TweakEventRaised(this);
}

// TweakPolledVar<float>

const TweakBase::Type TweakPolledVar<float>::GetType() const
{
    return Type_Float;
}

bool TweakPolledVar<float>::PollForChanges() // probably we could declare a generic one of these
{
    bool changed = (*m_ptr != m_cache);

    if (changed)
        m_cache = *m_ptr;

    return changed;
}

// TweakPolledVar<DirectX::XMFLOAT3>

const TweakBase::Type TweakPolledVar<DirectX::XMFLOAT3>::GetType() const
{
    return Type_Float3;
}

bool TweakPolledVar<DirectX::XMFLOAT3>::PollForChanges()
{
    bool changed = (m_ptr->x != m_cache.x || m_ptr->y != m_cache.y || m_ptr->z != m_cache.z);

    if (changed)
        m_cache = *m_ptr;

    return changed;
}
