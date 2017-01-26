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

void TweakClass::RegisterFloat(const char* name, float& memberVar)
{
    m_vars.push_back(new TweakPolledVar<float>(this, name, &memberVar));
}

void TweakClass::RegisterFloat3(const char* name, DirectX::XMFLOAT3& memberVar, const char** suffixes)
{
    std::string qualifiedName;

    qualifiedName = name; qualifiedName.append("."); qualifiedName.append(suffixes[0]);
    m_vars.push_back(new TweakPolledVar<float>(this, qualifiedName.c_str(), &memberVar.x));

    qualifiedName = name; qualifiedName.append("."); qualifiedName.append(suffixes[1]);
    m_vars.push_back(new TweakPolledVar<float>(this, qualifiedName.c_str(), &memberVar.y));

    qualifiedName = name; qualifiedName.append("."); qualifiedName.append(suffixes[2]);
    m_vars.push_back(new TweakPolledVar<float>(this, qualifiedName.c_str(), &memberVar.z));
}
