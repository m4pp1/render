#include "stdafx.h"
#include "Renderer/Mesh/Mesh.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "Renderer/Mesh/Animation/AnimationSet.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"
#include "Renderer/Material/GenericMaterial.h" // DEBUG: remove me
#ifdef MESH_DEBUG
#include "Renderer/DebugUtil/DebugLine.h"
#endif
#include "System/Log.h"

#if defined(MESH_DEBUG) && defined(MESH_RENDER_NORMALS)
const float MeshDebug_NormalScale = 0.5f;
#endif

Mesh::Mesh(
    PipelineState* pipelineState,
    VertexBuffer* vertexBuffer,
    IndexBuffer* indexBuffer,
    unsigned int numIndices,
    AnimationSet* animationSet,
    Skeleton* skeleton,
    Material* material,
    const Bounds& bounds,
    MeshDebugData* debugData)
    :   m_pipelineState(pipelineState)
    ,   m_vertexBuffer(vertexBuffer)
    ,   m_indexBuffer(indexBuffer)
    ,   m_numIndices(numIndices)
    ,   m_animationSet(animationSet)
    ,   m_skeleton(skeleton)
    ,   m_material(material)
    ,   m_bounds(bounds)
{
    #ifdef MESH_DEBUG
    assert(debugData);
    size_t dataSize = debugData->m_layout.GetStructSize() * debugData->m_numVertices;
    m_debugData = *debugData;
    m_debugData.m_streamData = new unsigned char[dataSize];
    memcpy(m_debugData.m_streamData, debugData->m_streamData, dataSize);
    #endif
}

Mesh::~Mesh()
{
    #ifdef MESH_DEBUG
    delete[] m_debugData.m_streamData;
    #endif

    MaterialManager::Free(m_material);

    delete m_vertexBuffer;
    delete m_indexBuffer;

    delete m_animationSet;

    Device::Get()->DestroyPipelineState(m_pipelineState);
}

void Mesh::DebugUpdate(float dt)
{
#if 0 // TODO: fixme, crashes vulkan
    if (GetAsyncKeyState('C'))
    {
        static float badTimer = 0;
        badTimer += dt; // this will be updated by each objects in the scene >_<

        Device* device = Device::Get();
        GenericMaterialPixelConstantBufferData* ptr = (GenericMaterialPixelConstantBufferData*)device->MapMaterialUniformBuffer(m_material, ShaderType_Frag, MaterialUniformSlot_Default);

        ptr->m_matDiffuseColour.x = sinf(badTimer);

        device->UnmapMaterialUniformBuffer(m_material, ShaderType_Frag, MaterialUniformSlot_Default);
    }
#endif
}

void Mesh::Render(Device* device, const ObjectRenderData& objectRenderData, StructuredBuffer* boneMatrices)
{
    // note, for an animated object: before calling this, you need to have called 
    // - MeshAnimator::Update() to build all the bone matrices (TODO: clearly there are instancing issues to be resolved here)
    device->SetPipelineState(m_pipelineState);

    // this isn't a trivial test here, but if m_pipelineState->m_pipelineStateSetup.m_vertCodeSetup.m_defines[] contains "SKINNING"
    // then it implies the current pipeline requires skinning data (see where that is set).
    // in the SetMaterial() call [which uses VulkanMaterial::Bind() to bind a descriptor set binding the current pipeline]
    // the bind validator has m_pipelineBindings[ShaderType_Vert] with a reference to set 4 (DescriptorSet_Skinning), 
    // but unless the following code runs, nothing will set them so we will fail with a validation 
    if (boneMatrices)
        device->SetGlobalBuffer(Device::GlobalBufferType_BoneMatrices, boneMatrices);

    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);

    device->SetMaterial(m_material);

    device->SetObjectRenderData(objectRenderData);

#ifdef MESH_HIDE_GEOM
#else
    device->DrawIndexed(m_numIndices, 0, 0);
#endif

    #if defined(MESH_DEBUG) && defined(MESH_RENDER_NORMALS)
    RenderMeshDebug(device, objectRenderData.m_worldMatrix);
    #endif
}

#if defined(MESH_DEBUG) && defined(MESH_RENDER_NORMALS)
void Mesh::RenderMeshDebug(Device* device, const glm::matrix& matrix)
{
    ScopedDebugEvent normals(device, "debugNormals");

    const VertexLayoutSetup& layout = m_debugData.m_layout;
    size_t offsetPos = layout.GetOffsetForSemantic(VertexLayoutSetup::Semantic_Position, 0);
    size_t offsetNormal = layout.GetOffsetForSemantic(VertexLayoutSetup::Semantic_Normal, 0);

    assert(offsetPos != -1);
    if (offsetNormal == -1)
        return;

    unsigned char* data = m_debugData.m_streamData;
    const size_t bytesPerRow = m_debugData.m_layout.GetStructSize();
    for (unsigned int v = 0; v < m_debugData.m_numVertices; ++v, data += bytesPerRow)
    {
        float* pos = (float*)(data + offsetPos);
        float* nrm = (float*)(data + offsetNormal);

        glm::vec3 posVec = (glm::vec3&)*pos;
        glm::vec3 nrmVec = (glm::vec3&)*nrm;
        nrmVec = nrmVec * MeshDebug_NormalScale;

        glm::vec3 endVec = posVec + nrmVec;

        posVec = glm::transform(posVec, matrix);
        endVec = glm::transform(endVec, matrix);

        DebugLine::Queue3D(posVec, endVec);
    }
}
#endif