#pragma once
#include "stdafx.h"

class TweakBase;
class TweakClass;
class TweakWindow;

// central singleton for managing (and polling) the vars
class TweakSystem
{
public:
    TweakSystem();
    ~TweakSystem();

    static TweakSystem& Get() { return g_tweak; }

    void SetTweakWindow(TweakWindow* tweakWindow);

    void Poll();
    void Dump();

    // INTERNAL: called automatically by TweakVar<> classes on ctor/dtor
    void RegisterVar(TweakBase* var, const char* name);
    void UnregisterVar(TweakBase* var);

private:
    static TweakSystem g_tweak;

    std::vector<TweakBase*> m_registered;
    TweakWindow* m_tweakWindow; // TODO: abstract me
};
