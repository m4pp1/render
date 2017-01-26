#include "stdafx.h"
#include "Tweak/TweakClass.h"
#include "Tweak/TweakSystem.h"
#include "Tweak/TweakVar.h"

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

void TweakClass::RegisterFloat3(const char* name, DirectX::XMFLOAT3& memberVar)
{
    std::string qualifiedName;

    qualifiedName = name; qualifiedName.append(".x");
    m_vars.push_back(new TweakPolledVar<float>(this, qualifiedName.c_str(), &memberVar.x));

    qualifiedName = name; qualifiedName.append(".y");
    m_vars.push_back(new TweakPolledVar<float>(this, qualifiedName.c_str(), &memberVar.y));

    qualifiedName = name; qualifiedName.append(".z");
    m_vars.push_back(new TweakPolledVar<float>(this, qualifiedName.c_str(), &memberVar.z));
    //m_vars.push_back(new TweakPolledVar<DirectX::XMFLOAT3>(this, name, &memberVar));
}
