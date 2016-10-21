#include "stdafx.h"
#include "SceneObject/SceneObjectType.h"
#include "SceneObject/MeshSceneObject.h"

SceneObject* Clone(SceneObject* cloneSource)
{
    switch (cloneSource->GetSceneObjectType())
    {
    case SceneObjectType_Base:
        return new SceneObject(cloneSource);
    case SceneObjectType_Mesh:
        return new MeshSceneObject((MeshSceneObject*)cloneSource);
    }

    assert(false);
    return NULL;
}