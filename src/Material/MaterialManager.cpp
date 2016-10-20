#include "stdafx.h"
#include "Material/MaterialManager.h"
#include "Material/MaterialSetup.h"
#include "Material/Material.h"

MaterialManager* MaterialManager::sm_this = NULL;

MaterialManager::MaterialManager()
{
    assert(sm_this == NULL);
    sm_this = this;
}

MaterialManager::~MaterialManager()
{
    assert(m_materials.size() == 0); // should all be freed by this point

    assert(sm_this);
    sm_this = NULL;
}

Material* MaterialManager::InternalLoad(const MaterialSetup& setup)
{
    assert(setup.m_name.size()); // caching is done by name, so callers need to provide one

    for (MaterialList::iterator iter = m_materials.begin(); iter != m_materials.end(); ++iter)
    {
        Material* mat = *iter;

        if (mat->GetName() == setup.m_name)
        {
            mat->AddRef();
            return mat;
        }
    }

    Material* newMaterial = new Material(setup); // TODO: lol this doesn't actually add it to m_materials. currently all the names are blank so this wouldn't work anyway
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
        }
        else
        {
            ++iter;
        }
    }
}
