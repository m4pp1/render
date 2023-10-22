#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Resources/ResourceParams.h"

class AssImpMeshResourceLoader : public ResourceLoader
{
public:
    AssImpMeshResourceLoader() {}
    bool SupportsExtension(const char* extension) override
    {
        return
            !strcmp(extension, "obj") ||
            !strcmp(extension, "dae") ||
            !strcmp(extension, "fbx") ||
            !strcmp(extension, "md5mesh") ||
            !strcmp(extension, "gltf");
    }
    void Import(const char* filename, const ResourceParams& params, SceneObject* attachObject) override;
};
