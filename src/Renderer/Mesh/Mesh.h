#pragma once
#include "stdafx.h"
#include "Maths/Bounds.h"
#include "Renderer/Mesh/MeshDebugData.h"

class ShaderCode;
class VertexShader;
class VertexLayout;
class PixelShader;
class VertexBuffer;
class IndexBuffer;
class Material;
class Device;
class Skeleton;
class AnimationSet;
class PipelineState;
struct MeshDebugData;
struct ObjectRenderData;
class StructuredBuffer;

class Mesh : public AlignedClass
{
public:
    Mesh(
        PipelineState* pipelineState,
        VertexBuffer* vertexBuffer,
        IndexBuffer* indexBuffer,
        unsigned int numIndices,
        AnimationSet* animationSet,
        Material* material,
        const Bounds& bounds,
        MeshDebugData* debugData);
    ~Mesh();

    void DebugUpdate(float dt); // TODO: temp - remove me
    void Render(Device* device, const ObjectRenderData& objectRenderData, StructuredBuffer* boneMatrices);

    const AnimationSet* GetAnimationSet() const { return m_animationSet; }
    const Bounds& GetBounds() const { return m_bounds; }
    Material* GetMaterial() { return m_material; }
    PipelineState* GetPipelineState() { return m_pipelineState; } // just for sort key generation

private:
    PipelineState* m_pipelineState;

    VertexBuffer* m_vertexBuffer;
    IndexBuffer* m_indexBuffer;
    unsigned int m_numIndices;

    AnimationSet* m_animationSet;

    Material* m_material;
    Bounds m_bounds;

    #ifdef MESH_DEBUG
    void RenderMeshDebug(Device* device, const DirectX::XMMATRIX& matrix);
    MeshDebugData m_debugData;
    #endif
};