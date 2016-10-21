#pragma once
#include "stdafx.h"
#include "Maths/Bounds.h"

class ShaderCode;
class VertexShader;
class VertexLayout;
class PixelShader;
class VertexBuffer;
class IndexBuffer;
class Material;
class Device;
class Skeleton;
class MeshAnimator;

class Mesh : public AlignedAllocationPolicy<16>
{
public:
    Mesh(
        VertexBuffer* vertexBuffer,
        IndexBuffer* indexBuffer,
        unsigned int numIndices,
        VertexShader* vertexShader,
        PixelShader* pixelShader,
        Skeleton* skeleton,
        MeshAnimator* meshAnim,
        Material* material,
        const Bounds& bounds);
    ~Mesh();

    void Update(float dt);
    void Render(Device* device, const DirectX::XMMATRIX& matrix);

    const Bounds& GetBounds() const { return m_bounds; }

private:
    VertexBuffer* m_vertexBuffer;
    IndexBuffer* m_indexBuffer;
    unsigned int m_numIndices;

    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;

    Skeleton* m_skeleton;
    MeshAnimator* m_meshAnim;

    Material* m_material;
    Bounds m_bounds;
};