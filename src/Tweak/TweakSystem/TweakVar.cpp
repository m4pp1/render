#include "stdafx.h"
#include "Tweak/TweakSystem/TweakVar.h"
#include "Tweak/TweakClass.h"

void TweakBase::NotifyChangedByTweakSystem()
{
    m_owner->TweakEventRaised(m_id);
}

// TweakPolledVar<float>

const TweakBase::Type TweakPolledVar<float>::GetType() const
{
    return Type_Float;
}

// TweakRangedPolledVar<float>

const TweakBase::Type TweakRangedPolledVar<float, float>::GetType() const
{
    return Type_RangedFloat;
}

// TweakPolledVar<int>

const TweakBase::Type TweakPolledVar<int>::GetType() const
{
    return Type_Int;
}

// TweakRangedPolledVar<int>

const TweakBase::Type TweakRangedPolledVar<int, int>::GetType() const
{
    return Type_RangedInt;
}

// TweakPolledVar<bool>

const TweakBase::Type TweakPolledVar<bool>::GetType() const
{
    return Type_Bool;
}
