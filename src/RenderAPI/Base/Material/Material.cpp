#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"

Material::Material(const MaterialSetup& setup)
    : m_name(setup.m_name)
    , m_refCount(1)
    , m_sceneRenderPass(setup.m_sceneRenderPass)
{
}

Material::~Material()
{
}

void Material::AddRef()
{
    ++m_refCount;
}

ULONG Material::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
