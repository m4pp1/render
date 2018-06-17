#include "stdafx.h"
#include "SceneObject/MeshSceneObject.h"
#include "Scene/SceneRenderPass.h"
#include "Mesh/Animation/Instance/MeshAnimator.h"
#include "Mesh/Mesh.h"
#include "Material/Material.inl"

const bool MeshSceneObjectDebug_RenderSkeleton = 0; // individual flags are inside Skeleton.cpp

MeshSceneObject::MeshSceneObject(Mesh* mesh)
    :   SceneObject()
    ,   m_mesh(mesh)
    ,   m_meshAnimator(NULL)
{
    if (mesh->GetAnimationSet())
        m_meshAnimator = new MeshAnimator(mesh->GetAnimationSet());

    m_bounds = m_mesh->GetBounds();
}

MeshSceneObject::MeshSceneObject(MeshSceneObject* cloneSource)
    :   SceneObject(cloneSource)
    ,   m_mesh(cloneSource->m_mesh)
    ,   m_meshAnimator(cloneSource->m_meshAnimator ? new MeshAnimator(cloneSource->m_meshAnimator->GetAnimationSet()) : NULL)
{
    Material* material = m_mesh->GetMaterial();
    m_sceneRenderPassMask = (1 << material->GetSceneRenderPass());
}

MeshSceneObject::~MeshSceneObject()
{
    if (m_meshAnimator)
        delete m_meshAnimator;

    if (IsClone() == false)
        delete m_mesh; // only delete shared resource if we're the master copy
}

void MeshSceneObject::Update(Scene* scene, float dt)
{
    if (m_meshAnimator)
        m_meshAnimator->Update(dt);
}

void MeshSceneObject::Render(Device* device, const DirectX::XMMATRIX& worldMatrix, const float opacity, const int sceneRenderPass)
{
    // TODO: this is weird
    if ((1 << sceneRenderPass) != m_sceneRenderPassMask)
        return;

    if (m_meshAnimator)
    {
        if (MeshSceneObjectDebug_RenderSkeleton)
            m_meshAnimator->DebugRender(device, GetWorldMatrix());

        m_meshAnimator->PreRender(device);
    }

    m_mesh->Render(device, worldMatrix, opacity);
}
