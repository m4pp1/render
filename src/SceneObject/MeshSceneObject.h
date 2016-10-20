#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"

class MeshSceneObject : public SceneObject
{
public:
    MeshSceneObject(class Mesh* mesh);
    ~MeshSceneObject();

    void Update(float dt);
    void Render(Device* device);

private:
    class Mesh* m_mesh;
};