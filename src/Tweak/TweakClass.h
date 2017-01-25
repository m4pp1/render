#pragma once
#include "stdafx.h"

class TweakBase;

// user classes derive from TweakClass
// this should be the only class you have to interact with
class TweakClass
{
public:
    friend class TweakSystem;
    friend class TweakBase;

    TweakClass();

    // delete any vars we hold (causing them to be unregistered from TweakSystem)
    ~TweakClass();

protected:
    // for registering member variables
    // these will [construct a TweakPolledVar to] be registered with the TweakSystem. 
    // it will poll for changes and update its ui.
    void RegisterFloat(const char* name, float& memberVar);
    void RegisterFloat3(const char* name, DirectX::XMFLOAT3& memberVar);

    // TweakSystem will call this back when *it* changes a variable.
    // hook this if you need to rebuild/upload a constant buffer for example.
    virtual void TweakEventRaised(TweakBase* var) {}

private:
    std::vector<TweakBase*> m_vars;
};
