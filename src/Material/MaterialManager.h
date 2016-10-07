#pragma once
#include "stdafx.h"

class Material;
struct MaterialSetup;

class MaterialManager
{
public:
    MaterialManager();
    ~MaterialManager();

    static Material* Load(const MaterialSetup& setup) { assert(sm_this); return sm_this->InternalLoad(setup); }
    static void Free(Material* material) { assert(sm_this); return sm_this->InternalFree(material); }

private:
    Material* InternalLoad(const MaterialSetup& setup);
    void InternalFree(Material* material);

private:
    typedef std::list<Material*> MaterialList;

    static MaterialManager* sm_this;
    MaterialList m_materials;
};