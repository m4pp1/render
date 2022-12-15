#include "stdafx.h"
#include "Tweak/TweakClass.h"
#ifdef ANDROID
// TWEAK-TODO:
#else
#include "Tweak/TweakSystem/TweakSystem.h"
#include "Tweak/TweakSystem/TweakVar.h"
#include "Renderer/DebugUtil/Options/TweakOptions.h"
#endif

const char* TweakClass::m_rgbSuffix[3] = { "R", "G", "B" };
const char* TweakClass::m_xyzSuffix[3] = { "X", "Y", "Z" };

TweakClass::TweakClass()
{
}

TweakClass::~TweakClass()
{
#ifdef TWEAK_ENABLED
    for (std::vector<TweakBase*>::iterator iter = m_vars.begin(); iter != m_vars.end(); ++iter)
    {
        TweakBase* base = *iter;
        delete base;
    }
#endif
}

void TweakClass::RegisterVar(TweakBase* var)
{
#ifdef TWEAK_ENABLED
    var->Register();
    m_vars.push_back(var);
#endif
}

std::string TweakClass::SuffixName(const char* name, EAxisType axisType, int index) const
{
    const char** suffixes = (axisType == AxisType_XYZ) ? m_xyzSuffix : m_rgbSuffix;
    std::string qualifiedName;

    qualifiedName = name; 
    qualifiedName.append("."); 
    qualifiedName.append(suffixes[index]);

    return qualifiedName;
}

void TweakClass::RegisterFloat(const char* name, float& memberVar, const int id)
{
    #ifdef TWEAK_ENABLED
    RegisterVar(new TweakPolledVar<float>(this, name, id, &memberVar));
    #endif
}

void TweakClass::RegisterFloat3(const char* name, glm::vec3& memberVar, EAxisType axisType, const int id)
{
    #ifdef TWEAK_ENABLED
    RegisterVar(new TweakPolledVar<float>(this, SuffixName(name, axisType, 0).c_str(), id, &memberVar.x));
    RegisterVar(new TweakPolledVar<float>(this, SuffixName(name, axisType, 1).c_str(), id, &memberVar.y));
    RegisterVar(new TweakPolledVar<float>(this, SuffixName(name, axisType, 2).c_str(), id, &memberVar.z));
    #endif
}

void TweakClass::RegisterRangedFloat(const char* name, float& memberVar, float minVal, float maxVal, const int id)
{
    #ifdef TWEAK_ENABLED
    RegisterVar(new TweakRangedPolledVar<float, float>(this, name, id, &memberVar, minVal, maxVal));
    #endif
}

void TweakClass::RegisterRangedFloat3(const char* name, glm::vec3& memberVar, EAxisType axisType, float minVal, float maxVal, const int id)
{
    #ifdef TWEAK_ENABLED
    RegisterVar(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 0).c_str(), id, &memberVar.x, minVal, maxVal));
    RegisterVar(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 1).c_str(), id, &memberVar.y, minVal, maxVal));
    RegisterVar(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 2).c_str(), id, &memberVar.z, minVal, maxVal));
    #endif
}

void TweakClass::RegisterInt(const char* name, int& memberVar, const int id)
{
#ifdef TWEAK_ENABLED
    RegisterVar(new TweakPolledVar<int>(this, name, id, &memberVar));
#endif
}

void TweakClass::RegisterRangedInt(const char* name, int& memberVar, int minVal, int maxVal, const int id)
{
#ifdef TWEAK_ENABLED
    RegisterVar(new TweakRangedPolledVar<int, int>(this, name, id, &memberVar, minVal, maxVal));
#endif
}

void TweakClass::RegisterBool(const char* name, bool& memberVar, const int id)
{
    #ifdef TWEAK_ENABLED
    RegisterVar(new TweakPolledVar<bool>(this, name, id, &memberVar));
    #endif
}

void TweakClass::RegisterCallback(const char* name, const int id)
{
    #ifdef TWEAK_ENABLED
    RegisterVar(new TweakCallback(this, name, id));
    #endif
}
