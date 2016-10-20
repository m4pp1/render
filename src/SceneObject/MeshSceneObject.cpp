#include "stdafx.h"
#include "SceneObject/MeshSceneObject.h"
#include "Mesh/Mesh.h"

MeshSceneObject::MeshSceneObject(Mesh* mesh)
    :   SceneObject()
    ,   m_mesh(mesh)
{
    m_bounds = m_mesh->GetBounds();
}

MeshSceneObject::~MeshSceneObject()
{
    delete m_mesh;
}

void MeshSceneObject::Update(float dt)
{
    m_mesh->Update(dt);
}

void MeshSceneObject::Render(Device* device)
{
    m_mesh->Render(device, GetWorldMatrix());
}