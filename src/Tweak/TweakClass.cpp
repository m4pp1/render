#include "stdafx.h"
#include "Tweak/TweakClass.h"
#include "Tweak/TweakSystem.h"
#include "Tweak/TweakVar.h"

const char* TweakClass::m_rgbSuffix[3] = { "R", "G", "B" };
const char* TweakClass::m_xyzSuffix[3] = { "X", "Y", "Z" };

TweakClass::TweakClass()
{
}

TweakClass::~TweakClass()
{
    for (std::vector<TweakBase*>::iterator iter = m_vars.begin(); iter != m_vars.end(); ++iter)
    {
        TweakBase* base = *iter;
        delete base;
    }
}

void TweakClass::RegisterVar(TweakBase* var)
{
    var->Register();
    m_vars.push_back(var);
}

std::string TweakClass::SuffixName(const char* name, EAxisType axisType, int index)
{
    const char** suffixes = (axisType == AxisType_XYZ) ? m_xyzSuffix : m_rgbSuffix;
    std::string qualifiedName;

    qualifiedName = name; 
    qualifiedName.append("."); 
    qualifiedName.append(suffixes[index]);

    return qualifiedName;
}

void TweakClass::RegisterFloat(const char* name, float& memberVar)
{
    RegisterVar(new TweakPolledVar<float>(this, name, &memberVar));
}

void TweakClass::RegisterFloat3(const char* name, DirectX::XMFLOAT3& memberVar, EAxisType axisType)
{
    RegisterVar(new TweakPolledVar<float>(this, SuffixName(name, axisType, 0).c_str(), &memberVar.x));
    RegisterVar(new TweakPolledVar<float>(this, SuffixName(name, axisType, 1).c_str(), &memberVar.y));
    RegisterVar(new TweakPolledVar<float>(this, SuffixName(name, axisType, 2).c_str(), &memberVar.z));
}

void TweakClass::RegisterRangedFloat(const char* name, float& memberVar, float minVal, float maxVal)
{
    RegisterVar(new TweakRangedPolledVar<float, float>(this, name, &memberVar, minVal, maxVal));
}

void TweakClass::RegisterRangedFloat3(const char* name, DirectX::XMFLOAT3& memberVar, EAxisType axisType, float minVal, float maxVal)
{
    RegisterVar(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 0).c_str(), &memberVar.x, minVal, maxVal));
    RegisterVar(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 1).c_str(), &memberVar.y, minVal, maxVal));
    RegisterVar(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 2).c_str(), &memberVar.z, minVal, maxVal));
}
