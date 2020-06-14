#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Resources/ResourceParams.h"

class Resource;
class ResourceParams;
class SceneObject;

namespace Resources
{
    void Init();
    void RegisterLoader(ResourceLoader* loader);
    void Done();

    Resource* Load(const char* filename, const ResourceParams& params);
    void Free(Resource* resource);

    SceneObject* CreateInstance(Resource* resource); // instances can simply be 'delete'd
};