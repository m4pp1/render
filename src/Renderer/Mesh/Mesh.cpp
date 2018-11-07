#include "stdafx.h"
#include "Renderer/Mesh/Mesh.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "Renderer/Mesh/Animation/AnimationSet.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/Material.inl"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"
#include "Renderer/Material/GenericMaterial.h" // DEBUG: remove me
#ifdef MESH_DEBUG
#include "RenderAPI/Core/DebugUtil/Line.h"
#endif
#include "System/Log.h"

#ifdef MESH_DEBUG
const bool MeshDebug_RenderNormals = 0;
const float MeshDebug_NormalScale = 0.5f;
#endif

#ifdef DEBUG_ALLOW_SHADER_REBUILD
std::vector<Mesh*> g_allMeshes;
#endif

Mesh::Mesh(
    PipelineState* pipelineState,
    VertexBuffer* vertexBuffer,
    IndexBuffer* indexBuffer,
    unsigned int numIndices,
    VertexShader* vertexShader,
    PixelShader* pixelShader,
    AnimationSet* animationSet,
    Material* material,
    const Bounds& bounds,
    MeshDebugData* debugData)
    :   m_pipelineState(pipelineState)
    ,   m_vertexBuffer(vertexBuffer)
    ,   m_indexBuffer(indexBuffer)
    ,   m_numIndices(numIndices)
    ,   m_vertexShader(vertexShader)
    ,   m_pixelShader(pixelShader)
    ,   m_animationSet(animationSet)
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

    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    g_allMeshes.push_back(this);
    #endif
}

Mesh::~Mesh()
{
    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    std::vector<Mesh*>::iterator iter = std::find(g_allMeshes.begin(), g_allMeshes.end(), this);
    assert(iter != g_allMeshes.end());
    g_allMeshes.erase(iter);
    #endif

    #ifdef MESH_DEBUG
    delete[] m_debugData.m_streamData;
    #endif

    MaterialManager::Free(m_material);

    delete m_vertexShader;
    delete m_pixelShader;

    delete m_vertexBuffer;
    delete m_indexBuffer;

    delete m_animationSet;

    delete m_pipelineState; // MAT_TODO: probably we can cache these
}

void Mesh::RebuildAllShaders(Device* device)
{
    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    Log("Rebuilding shaders...\n");
    for(std::vector<Mesh*>::iterator iter = g_allMeshes.begin(); iter != g_allMeshes.end(); ++iter)
    {
        Mesh* mesh = *iter;

        device->RecompileShaders(
            &mesh->m_vertexShader, 
            &mesh->m_pixelShader);
    }
    #endif
}

void Mesh::DebugUpdate(float dt)
{
    if (GetAsyncKeyState('C'))
    {
        static float badTimer = 0;
        badTimer += dt; // this will be updated by each objects in the scene >_<

        Device* device = Device::Get();
        GenericMaterialPixelConstantBufferData* ptr = (GenericMaterialPixelConstantBufferData*)device->Map(m_material, ShaderType_Frag, MaterialUniformSlot_Default);

        ptr->m_matDiffuseColour.x = sinf(badTimer);

        device->Unmap(m_material, ShaderType_Frag, MaterialUniformSlot_Default);
    }
}

void Mesh::Render(Device* device, const ObjectRenderData& objectRenderData)
{
    // note, for an animated object: before calling this, you need to have called 
    // - MeshAnimator::Update() to build all the bone matrices (TODO: clearly there are instancing issues to be resolved here)
    // - MeshAnimator::PreRender() on the device to set the bone matrix constant buffer

    device->SetObjectRenderData(objectRenderData);
    
    device->SetPipelineState(m_pipelineState);
	//m_material->PreRender(device);

    device->SetVertexShader(m_vertexShader);    // LEGACY
    device->SetPixelShader(m_pixelShader);      // LEGACY
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);
    device->SetMaterial(m_material);
    device->SetTopology(Device::Topology_TriList);
    device->DrawIndexed(m_numIndices, 0, 0);

    //m_material->PostRender(device); // TODO: PopMaterial

    #ifdef MESH_DEBUG
    if (MeshDebug_RenderNormals)
        RenderMeshDebug(device, objectRenderData.m_worldMatrix);
    #endif
}

#ifdef MESH_DEBUG
void Mesh::RenderMeshDebug(Device* device, const DirectX::XMMATRIX& matrix)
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

        DirectX::XMVECTOR posVec = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)pos);
        DirectX::XMVECTOR nrmVec = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)nrm);
        nrmVec = DirectX::XMVectorScale(nrmVec, MeshDebug_NormalScale);

        DirectX::XMVECTOR endVec = DirectX::XMVectorAdd(posVec, nrmVec);

        posVec = DirectX::XMVector3Transform(posVec, matrix);
        endVec = DirectX::XMVector3Transform(endVec, matrix);

        Line::Queue3D(posVec, endVec);
    }
}
#endif