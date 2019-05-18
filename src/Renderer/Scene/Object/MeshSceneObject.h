#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"

class Mesh;
class MeshAnimator;

class MeshSceneObject : public SceneObject
{
public:
    MeshSceneObject(Mesh* mesh);
    ~MeshSceneObject();

protected:
    MeshSceneObject(MeshSceneObject* cloneSource);
    virtual SceneObject* CloneSelf() { return new MeshSceneObject(this); }

    void Update(Scene* scene, float dt);
    void Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const;

private:
    Mesh* m_mesh;
    MeshAnimator* m_meshAnimator;
};