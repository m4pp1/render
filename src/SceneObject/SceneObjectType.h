#pragma once
#include "SceneObject/SceneObject.h"

enum SceneObjectType
{
    SceneObjectType_Base = 0,   // 0 must be SceneObject (base), as this is the default parameter for it's ctor
    SceneObjectType_Mesh,

    num_SceneObjectType
};

SceneObject* Clone(SceneObject* cloneSource);
