#include "stdafx.h"
#include "Tweak/TweakVar.h"
#include "Tweak/TweakClass.h"

void TweakBase::NotifyChangedByTweakSystem()
{
    m_owner->TweakEventRaised(this);
}

// TweakPolledVar<float>

bool TweakPolledVar<float>::PollForChanges() // probably we could declare a generic one of these
{
    bool changed = (*m_ptr != m_cache);

    if (changed)
        m_cache = *m_ptr;

    return changed;
}

const TweakBase::Type TweakPolledVar<float>::GetType() const
{
    return Type_Float;
}

// TweakRangedPolledVar<float>

const TweakBase::Type TweakRangedPolledVar<float, float>::GetType() const
{
    return Type_RangedFloat;
}
