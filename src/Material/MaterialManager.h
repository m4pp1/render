#pragma once
#include "stdafx.h"

class Material;

class MaterialManager
{
public:
    MaterialManager();
    ~MaterialManager();

    static Material* Load(const std::string& name, struct aiMaterial* data) { assert(sm_this); return sm_this->InternalLoad(name, data); }
    static void Free(Material* material) { assert(sm_this); return sm_this->InternalFree(material); }

private:
    Material* InternalLoad(const std::string& name, struct aiMaterial* data);
    void InternalFree(Material* material);

private:
    typedef std::list<Material*> MaterialList;

    static MaterialManager* sm_this;
    MaterialList m_materials;
};