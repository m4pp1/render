#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Resources/ResourceParams.h"

class Resource; // opaque handle
class SceneObject;

namespace Resources
{
    void Init();
    void RegisterLoader(ResourceLoader* loader);
    void Done();

    // Load/Free() pair
    // - Load(): if the resource is already loaded, the refcount will be increased
    // - Free(): decrease refcount and unload
    Resource* Load(const char* filename, const ResourceParams& params);
    void Free(Resource* resource);

    // create a copy of the resource as a child of attachObject.
    // that child object should then keep a reference to the resource and Free() it when deleted.
    SceneObject* CreateInstance(Resource* resource, SceneObject* attachObject);

    // return the resource system's copy of the SceneObject (ie. do not duplicate any objects).
    // as above, whatever calls this should manage its reference to the resource.
    SceneObject* GetRootAndAddRef(Resource* resource);
};