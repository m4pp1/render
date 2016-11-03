#include "stdafx.h"
#include "Mesh/Mesh.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"
#include "Material/Material.h"
#include "Material/MaterialManager.h"
#include "Mesh/Animation/Skeleton.h"
#include "Mesh/Animation/AnimationSet.h"
#include "Device.h"

Mesh::Mesh(
    VertexBuffer* vertexBuffer,
    IndexBuffer* indexBuffer,
    unsigned int numIndices,
    VertexShader* vertexShader,
    PixelShader* pixelShader,
    AnimationSet* animationSet,
    Material* material,
    const Bounds& bounds)
    :   m_vertexBuffer(vertexBuffer)
    ,   m_indexBuffer(indexBuffer)
    ,   m_numIndices(numIndices)
    ,   m_vertexShader(vertexShader)
    ,   m_pixelShader(pixelShader)
    ,   m_animationSet(animationSet)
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

    delete m_animationSet;
}

void Mesh::Render(Device* device, const DirectX::XMMATRIX& matrix)
{
    // note, for an animated object: before calling this, you need to have called 
    // - MeshAnimator::Update() to build all the bone matrices
    // - MeshAnimator::PreRender() on the device to set the bone matrix constant buffer

    Device::PerObjectConstants objectConstants; // TODO: most of this should be in Material abstraction?
    objectConstants.m_matDiffuseColour = m_material->m_diffuseColour;
    objectConstants.m_matSpecularColourShininess = m_material->m_specularColour;
    objectConstants.m_oneOverHeightMapSize.x = m_material->m_oneOverHeightMapW;
    objectConstants.m_oneOverHeightMapSize.y = m_material->m_oneOverHeightMapH;
    objectConstants.m_matAmbientColour = m_material->m_ambientColour;
    objectConstants.m_reflectivity = m_material->m_reflectivity;
    device->SetPerObjectConstants(matrix, &objectConstants);

    device->PushRasteriserState(m_material->m_rasteriserState);

    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);
    device->SetMaterial(m_material);
    device->SetTopology(Device::Topology_TriList);
    device->DrawIndexed(m_numIndices, 0, 0);

    device->PopRasteriserState();
}