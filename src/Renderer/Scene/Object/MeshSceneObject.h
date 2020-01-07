#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"

// test code to confirm there's no weird jittering if we don't update every frame
//#define DEBUG_MESH_UPDATE_ALTERNATE_FRAMES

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
    #ifdef DEBUG_MESH_UPDATE_ALTERNATE_FRAMES
    int m_framesUntilUpdate;
    #endif
};