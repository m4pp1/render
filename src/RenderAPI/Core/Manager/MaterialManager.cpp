#include "stdafx.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Device.h"

MaterialManager* MaterialManager::sm_this = NULL;

MaterialManager::MaterialManager(Device* device)
{
    assert(sm_this == NULL);
    sm_this = this;

    /* TODO: this cannot happen here, likely we remove it entirely
    Material::StaticInit(device);*/
}

MaterialManager::~MaterialManager()
{
    /* TODO: as ctor
    Material::StaticDone();*/

    assert(m_materials.size() == 0); // should all be freed by this point

    assert(sm_this);
    sm_this = NULL;
}

Material* MaterialManager::InternalGetAndAddRef(const std::string& name)
{
    assert(name.size()); // caching is done by name, so callers need to provide one

    for (MaterialList::iterator iter = m_materials.begin(); iter != m_materials.end(); ++iter)
    {
        Material* mat = *iter;

        if (mat->GetName() == name)
        {
            mat->AddRef();
            return mat;
        }
    }

    return NULL;
}

Material* MaterialManager::InternalAlloc(MaterialSetup& setup)
{
    assert(setup.m_name.size()); // caching is done by name, so callers need to provide one
    assert(InternalGetAndAddRef(setup.m_name) == NULL); // note: in release, this will leak a reference to the old object. this case shouldn't be allowed anyway.

    Material* newMaterial = Device::Get()->CreateMaterial(setup);
    m_materials.push_back(newMaterial);
    return newMaterial;
}

void MaterialManager::InternalFree(Material* material)
{
    MaterialList::iterator iter = m_materials.begin();
    while (iter != m_materials.end())
    {
        Material* mat = *iter;

        if (mat == material)
        {
            if (mat->Release() == 0)
            {
                iter = m_materials.erase(iter);
                delete mat;
            }
            return;
        }
        else
        {
            ++iter;
        }
    }

    assertm(false, "MaterialManager tried to free a material which was not registered");
}
