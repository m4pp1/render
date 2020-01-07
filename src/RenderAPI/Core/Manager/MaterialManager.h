#pragma once
#include "stdafx.h"

class Device;
class Material;
struct MaterialSetup;
class PipelineState;

class MaterialManager
{
public:
    MaterialManager(Device* device);
    ~MaterialManager();

    static Material* GetAndAddRef(const std::string& name) { assert(sm_this); return sm_this->InternalGetAndAddRef(name); }
    static Material* Alloc(PipelineState* pipeline, const MaterialSetup& setup) { assert(sm_this); return sm_this->InternalAlloc(pipeline, setup); }
    static void Free(Material* material) { assert(sm_this); return sm_this->InternalFree(material); }

private:
    Material* InternalGetAndAddRef(const std::string& name);
    Material* InternalAlloc(PipelineState* pipeline, const MaterialSetup& setup);
    void InternalFree(Material* material);

private:
    typedef std::list<Material*> MaterialList;

    static MaterialManager* sm_this;
    MaterialList m_materials;
};