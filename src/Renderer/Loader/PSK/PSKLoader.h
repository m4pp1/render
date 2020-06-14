#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Resources/ResourceParams.h"

class PSKResourceLoader : public ResourceLoader
{
public:
    PSKResourceLoader() {}
    bool SupportsExtension(const char* extension) override
    {
        return !strcmp(extension, "psk");
    }
    void Import(const char* filename, const ResourceParams& params, SceneObject* attachObject) override;
};
