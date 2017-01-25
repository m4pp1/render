#pragma once
#include "stdafx.h"
#include "Tweak/TweakSystem.h"

class TweakClass;

// base class for a tweakable variable, so things can hold a pointer to it.
// we avoid any manipulation (ie. ui editing) here, it will be implemented in TweakControls
class TweakBase
{
public:
    enum Type
    {
        Type_Float,
        Type_Float3,

        num_type
    };

public:
    friend class TweakSystem;
    friend class TweakControl;

    TweakBase(TweakClass* owner, const char* name)
        : m_owner(owner)
        , m_name(name)
    {
    }
    virtual ~TweakBase() {}

    virtual const Type GetType() const = 0;
    virtual bool PollForChanges() = 0;

    void NotifyChangedByTweakSystem();

protected:
    TweakClass* m_owner;
    std::string m_name;
};

// derived template class for each class we need to tweak
// (any implementation specifics are in the cpp)
template <typename T>
class TweakPolledVar : public TweakBase
{
public:
    TweakPolledVar(TweakClass* owner, const char* name, T* ref)
        : TweakBase(owner, name)
        , m_ptr(ref)
    {
        TweakSystem::Get().RegisterVar(this, name);
        m_cache = *m_ptr;
    }

    ~TweakPolledVar()
    {
        TweakSystem::Get().UnregisterVar(this);
    }

    virtual const Type GetType() const;
    virtual bool PollForChanges();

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
