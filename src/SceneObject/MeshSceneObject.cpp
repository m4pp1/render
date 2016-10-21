#include "stdafx.h"
#include "SceneObject/MeshSceneObject.h"
#include "Mesh/Animation/Instance/MeshAnimator.h"
#include "Mesh/Mesh.h"

const bool MeshSceneObjectDebug_RenderSkeleton = 1; // individual flags are inside Skeleton.cpp

MeshSceneObject::MeshSceneObject(Mesh* mesh)
    :   SceneObject()
    ,   m_mesh(mesh)
{
    m_meshAnimator = new MeshAnimator(mesh->GetAnimationSet());
    m_bounds = m_mesh->GetBounds();
}

MeshSceneObject::~MeshSceneObject()
{
    delete m_meshAnimator;
    delete m_mesh;
}

void MeshSceneObject::Update(float dt)
{
    m_meshAnimator->Update(dt);
}

void MeshSceneObject::Render(Device* device)
{
    if (MeshSceneObjectDebug_RenderSkeleton)
        m_meshAnimator->DebugRender(device, GetWorldMatrix());

    m_meshAnimator->PreRender(device);
    m_mesh->Render(device, GetWorldMatrix());
}
