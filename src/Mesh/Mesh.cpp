#include "stdafx.h"
#include "Mesh/Mesh.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"
#include "Material/Material.h"
#include "Material/MaterialManager.h"
#include "Mesh/Animation/Skeleton.h"
#include "Mesh/Animation/MeshAnimator.h"
#include "Device.h"

const bool MeshDebug_FreezeAnimation = 0;
const bool MeshDebug_RenderSkeleton = 1; // individual flags are inside Skeleton.cpp

Mesh::Mesh(
    VertexBuffer* vertexBuffer,
    IndexBuffer* indexBuffer,
    unsigned int numIndices,
    VertexShader* vertexShader,
    PixelShader* pixelShader,
    Skeleton* skeleton,
    MeshAnimator* meshAnim,
    Material* material,
    const Bounds& bounds)
    :   m_vertexBuffer(vertexBuffer)
    ,   m_indexBuffer(indexBuffer)
    ,   m_numIndices(numIndices)
    ,   m_vertexShader(vertexShader)
    ,   m_pixelShader(pixelShader)
    ,   m_skeleton(skeleton)
    ,   m_meshAnim(meshAnim)
    ,   m_material(material)
    ,   m_bounds(bounds)
{
}

Mesh::~Mesh()
{
    MaterialManager::Free(m_material);

    delete m_vertexShader;
    delete m_pixelShader;

    delete m_vertexBuffer;
    delete m_indexBuffer;

    delete m_skeleton;
    delete m_meshAnim;
}

void Mesh::Update(float dt)
{
    if (m_meshAnim)
        m_meshAnim->Update(MeshDebug_FreezeAnimation ? 0 : dt);
}

void Mesh::Render(Device* device, const DirectX::XMMATRIX& matrix)
{
    if (m_meshAnim)
        m_meshAnim->PreRender(device);

    device->SetPerObjectConstants(matrix, m_material->m_hasDiffuseColour ? &m_material->m_diffuseColour : NULL);
    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);
    device->SetMaterial(m_material);
    device->SetTopology(Device::Topology_TriList);
    device->DrawIndexed(m_numIndices, 0, 0);

    if (m_skeleton && MeshDebug_RenderSkeleton)
        m_skeleton->DebugRender(matrix);
}