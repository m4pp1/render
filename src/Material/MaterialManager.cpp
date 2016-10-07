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
    for (MaterialList::iterator iter = m_materials.begin(); iter != m_materials.end(); ++iter)
    {
        Material* mat = *iter;

        Free(mat);
    }

    assert(sm_this);
    sm_this = NULL;
}

Material* MaterialManager::InternalLoad(const MaterialSetup& setup)
{
    for (MaterialList::iterator iter = m_materials.begin(); iter != m_materials.end(); ++iter)
    {
        Material* mat = *iter;

        if (mat->GetName() == setup.m_name)
        {
            mat->AddRef();
            return mat;
        }
    }

    return new Material(setup); // TODO: lol this doesn't actually add it to m_materials. currently all the names are blank so this wouldn't work anyway
}

void MaterialManager::InternalFree(Material* material)
{
    MaterialList::iterator iter = m_materials.begin();
    while (iter != m_materials.end())
    {
        Material* mat = *iter;

        if (mat == material && mat->Release() == 1)
        {
            iter = m_materials.erase(iter);
        }
        else
        {
            ++iter;
        }
    }
}
