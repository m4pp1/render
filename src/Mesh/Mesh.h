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
class AnimationSet;

class Mesh : public AlignedAllocationPolicy<16>
{
public:
    Mesh(
        VertexBuffer* vertexBuffer,
        IndexBuffer* indexBuffer,
        unsigned int numIndices,
        VertexShader* vertexShader,
        PixelShader* pixelShader,
        AnimationSet* animationSet,
        Material* material,
        const Bounds& bounds);
    ~Mesh();

    void Render(Device* device, const DirectX::XMMATRIX& matrix);

    const AnimationSet* GetAnimationSet() const { return m_animationSet; }
    const Bounds& GetBounds() const { return m_bounds; }

private:
    VertexBuffer* m_vertexBuffer;
    IndexBuffer* m_indexBuffer;
    unsigned int m_numIndices;

    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;

    AnimationSet* m_animationSet;

    Material* m_material;
    Bounds m_bounds;
};