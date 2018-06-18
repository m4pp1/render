#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"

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
    void Render(Device* device, const DirectX::XMMATRIX& worldMatrix, const float opacity, const SceneRenderPass sceneRenderPass);

private:
    Mesh* m_mesh;
    MeshAnimator* m_meshAnimator;
};