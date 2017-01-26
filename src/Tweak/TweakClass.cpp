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
    m_vars.push_back(new TweakPolledVar<float>(this, name, &memberVar, TweakBase::Type_Float));
}

void TweakClass::RegisterFloat3(const char* name, DirectX::XMFLOAT3& memberVar, EAxisType axisType)
{
    m_vars.push_back(new TweakPolledVar<float>(this, SuffixName(name, axisType, 0).c_str(), &memberVar.x, TweakBase::Type_Float));
    m_vars.push_back(new TweakPolledVar<float>(this, SuffixName(name, axisType, 1).c_str(), &memberVar.y, TweakBase::Type_Float));
    m_vars.push_back(new TweakPolledVar<float>(this, SuffixName(name, axisType, 2).c_str(), &memberVar.z, TweakBase::Type_Float));
}

void TweakClass::RegisterRangedFloat(const char* name, float& memberVar, float minVal, float maxVal)
{
    m_vars.push_back(new TweakRangedPolledVar<float, float>(this, name, &memberVar, TweakBase::Type_RangedFloat, minVal, maxVal));
}

void TweakClass::RegisterRangedFloat3(const char* name, DirectX::XMFLOAT3& memberVar, EAxisType axisType, float minVal, float maxVal)
{
    m_vars.push_back(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 0).c_str(), &memberVar.x, TweakBase::Type_RangedFloat, minVal, maxVal));
    m_vars.push_back(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 1).c_str(), &memberVar.y, TweakBase::Type_RangedFloat, minVal, maxVal));
    m_vars.push_back(new TweakRangedPolledVar<float, float>(this, SuffixName(name, axisType, 2).c_str(), &memberVar.z, TweakBase::Type_RangedFloat, minVal, maxVal));
}
