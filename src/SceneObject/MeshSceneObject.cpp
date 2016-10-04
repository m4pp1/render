#include "stdafx.h"
#include "SceneObject/MeshSceneObject.h"
#include "Mesh/Mesh.h"

MeshSceneObject::MeshSceneObject(Mesh* mesh)
    :   SceneObject()
    ,   m_mesh(mesh)
{
}

void MeshSceneObject::Render(Device* device)
{
    m_mesh->Render(device, GetWorldMatrix());
}