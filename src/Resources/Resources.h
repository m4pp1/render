#pragma once
#include "stdafx.h"

class Resource;
class SceneObject;

namespace Resources
{
    const unsigned int LoadFlags_Default =      0;
    const unsigned int LoadFlags_NoLights =     1;

    void Init();
    void Done();

    Resource* Load(const char* filename, unsigned int resourceLoadFlags);
    void Free(Resource* resource);

    SceneObject* CreateInstance(Resource* resource); // instances can simply be 'delete'd
};