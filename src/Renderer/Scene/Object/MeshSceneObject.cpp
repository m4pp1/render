#include "stdafx.h"
#include "Renderer/Scene/Object/MeshSceneObject.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/Mesh/Animation/Instance/MeshAnimator.h"
#include "Renderer/Mesh/Mesh.h"
#include "RenderAPI/Base/Material/Material.h"
#include "System/crc32.h"

MeshSceneObject::MeshSceneObject(const Setup& setup)
    :   SceneObject(setup)
    ,   m_mesh(setup.mesh)
    ,   m_meshAnimator(NULL)
    #ifdef DEBUG_MESH_UPDATE_ALTERNATE_FRAMES
    ,   m_framesUntilUpdate(0)
    #endif
{
    if (m_mesh->GetSkeleton())
        m_meshAnimator = new MeshAnimator(m_mesh->GetSkeleton(), m_mesh->GetAnimationSet());

    m_bounds = m_mesh->GetBounds();
}

MeshSceneObject::MeshSceneObject(MeshSceneObject* cloneSource)
    :   SceneObject(cloneSource)
    ,   m_mesh(cloneSource->m_mesh)
    ,   m_meshAnimator(cloneSource->m_meshAnimator ? 
            new MeshAnimator(cloneSource->m_mesh->GetSkeleton(), cloneSource->m_meshAnimator->GetAnimationSet()) : 
            NULL)
{
    Material* material = m_mesh->GetMaterial();
    m_sceneRenderPassMask = (1 << material->GetSceneRenderPass()) | (1 << SceneRenderPass_Shadow);

    RollingCRC crcHi, crcLo;
    crcHi.Add(m_mesh->GetPipelineState());
    crcLo.Add(material);
    m_sortKey = (uint64_t)crcHi.Get() << 32 | crcLo.Get();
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
    m_mesh->DebugUpdate(dt);

    if (m_meshAnimator)
    {
        #ifdef DEBUG_MESH_UPDATE_ALTERNATE_FRAMES
        if (m_framesUntilUpdate)
        {
            m_framesUntilUpdate--;
        }
        else
        {
            m_meshAnimator->Update(dt);
            m_framesUntilUpdate = 1;
        }
        #else
        m_meshAnimator->Update(dt);
        #endif
    }
}

void MeshSceneObject::Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const
{
    StructuredBuffer* boneMatrices = nullptr;

    assert((1 << sceneRenderPass) & m_sceneRenderPassMask); // changed == to & so meshes can now appear in multiple passes (eg. opaque and shadow)

    if (m_meshAnimator)
    {
        #ifdef MESH_DEBUG
        if (gDebugMeshOptions.RenderSkeleton)
            if (sceneRenderPass != SceneRenderPass_Shadow) // see runInitables comment in View::RenderBegin()
                m_meshAnimator->DebugRender(device, GetWorldMatrix());
        #endif

        boneMatrices = m_meshAnimator->GetBoneMatrices();
    }

    m_mesh->Render(device, objectRenderData, boneMatrices);
}

void MeshSceneObject::ImportAnimations(MeshSceneObject* other)
{
    // TODO: some kind of compatibility checking between the two skeletons
    m_meshAnimator->ImportAnimations(other->m_meshAnimator->GetAnimationSet());
}

void MeshSceneObject::SetAnimation(const size_t index)
{
    m_meshAnimator->SetAnimation(index);
}
