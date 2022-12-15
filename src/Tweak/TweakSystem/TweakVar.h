#pragma once
#include "stdafx.h"
#include "Tweak/TweakSystem/TweakSystem.h"

class TweakClass;

// base class for a tweakable variable, so things can hold a pointer to it.
// we avoid any manipulation (ie. ui editing) here, it will be implemented in TweakControls
class TweakBase
{
public:
    enum Type
    {
        Type_Callback,
        Type_Float,
        Type_RangedFloat,
        Type_Int,
        Type_RangedInt,
        Type_Bool,

        num_type
    };

public:
    friend class TweakSystem;
    friend class TweakWindow;

    TweakBase(TweakClass* owner, const char* name, const int id)
        : m_owner(owner)
        , m_name(name)
        , m_id(id)
    {
    }

    void Register()
    {
        TweakSystem::Get().RegisterVar(this, m_name.c_str());
    }

    virtual ~TweakBase()
    {
        TweakSystem::Get().UnregisterVar(this);
    }

    const char* GetName() const { return m_name.c_str(); }
    const int GetID() const { return m_id; }

    virtual const Type GetType() const = 0;
    virtual bool PollForChanges() = 0;

    void NotifyChangedByTweakSystem();

protected:
    TweakClass* m_owner;
    std::string m_name;
    int m_id;
};

class TweakCallback : public TweakBase
{
public:
    TweakCallback(TweakClass* owner, const char* name, const int id)
        : TweakBase(owner, name, id)
    {
    }

    virtual const Type GetType() const { return Type_Callback; }
    virtual bool PollForChanges() { return false; }
};

// derived template class for each class we need to tweak
// (any implementation specifics are in the cpp)
template <typename T>
class TweakPolledVar : public TweakBase
{
public:
    TweakPolledVar(TweakClass* owner, const char* name, const int id, T* ref)
        : TweakBase(owner, name, id)
        , m_ptr(ref)
    {
        m_cache = *m_ptr;
    }

    virtual const Type GetType() const;
    virtual bool PollForChanges()
    {
        bool changed = (*m_ptr != m_cache);

        if (changed)
            m_cache = *m_ptr;

        return changed;
    }

    const T* GetForTweakSystem() const
    {
        return m_ptr;
    }

    void SetFromTweakSystem(const T& newVal)
    {
        *m_ptr = newVal;
        m_cache = *m_ptr;

        NotifyChangedByTweakSystem();
    }

private:
    T* m_ptr;
    T m_cache;
};

// T = type to use, R = range (eg. so we could have a FLOAT3, but its range is a float)
template <typename T, typename R>
class TweakRangedPolledVar : public TweakPolledVar<T>
{
public:
    TweakRangedPolledVar(TweakClass* owner, const char* name, const int id, T* ref, R minVal, R maxVal)
        : TweakPolledVar(owner, name, id, ref)
        , m_min(minVal)
        , m_max(maxVal)
    {
    }

    virtual const Type GetType() const;

    R m_min;
    R m_max;

private:
    TweakRangedPolledVar(TweakClass* owner, const char* name, T* ref);
};
