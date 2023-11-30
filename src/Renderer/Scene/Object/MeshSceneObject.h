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
    friend class SceneObject;
    struct Setup : public SceneObject::Setup
    {
        Mesh* mesh;
    };
    ~MeshSceneObject();

    typedef SceneObject Super;
    static const SceneObjectType Type = 'MESH';
    bool IsA(SceneObjectType type) const override { return type == Type || Super::IsA(type); }

    void ImportAnimations(MeshSceneObject* other);
    void SetAnimation(const size_t index);

protected:
    MeshSceneObject(const Setup& setup);
    MeshSceneObject(MeshSceneObject* cloneSource);
    virtual SceneObject* CloneSelf() override { return new MeshSceneObject(this); }

    void Update(Scene* scene, float dt) override;
    void Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const override;

private:
    Mesh* m_mesh;
    MeshAnimator* m_meshAnimator;
    #ifdef DEBUG_MESH_UPDATE_ALTERNATE_FRAMES
    int m_framesUntilUpdate;
    #endif
};