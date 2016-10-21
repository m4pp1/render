#pragma once
#include "stdafx.h"

class Resource;
class SceneObject;

namespace Resources
{
    void Init();
    void Done();

    Resource* Load(const char* filename);
    void Free(Resource* resource);

    SceneObject* CreateInstance(Resource* resource); // instances can simply be 'delete'd
    void ReleaseInstance(SceneObject* root); // this is ONLY for use in SceneObject::~SceneObject()
};