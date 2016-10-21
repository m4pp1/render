#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"

class Mesh;
class MeshAnimator;

class MeshSceneObject : public SceneObject
{
public:
    MeshSceneObject(Mesh* mesh);
    MeshSceneObject(MeshSceneObject* cloneSource);
    ~MeshSceneObject();

    void Update(float dt);
    void Render(Device* device);

private:
    Mesh* m_mesh;
    MeshAnimator* m_meshAnimator;
};