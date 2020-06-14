#pragma once
#include "Renderer/Scene/Resources/ResourceParams.h"

class Material;
class Texture;
struct GenericMaterialSetup;

class W2MeshResourceLoader : public ResourceLoader
{
public:
    W2MeshResourceLoader() {}
    bool SupportsExtension(const char* extension) override
    {
        return !strcmp(extension, "w2mesh") || !strcmp(extension, "w2mi");
    }
    void Import(const char* filename, const ResourceParams& params, SceneObject* attachObject) override;
};

// internal
bool ImportW2MIMaterial(const char* filename, const ResourceParams& params, GenericMaterialSetup& matSetup);
Texture* ImportXBM(const char* filename, const ResourceParams& params);
