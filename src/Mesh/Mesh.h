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
struct Skeleton;
class MeshAnimator;

class Mesh
{
public:
    Mesh(const struct aiMesh* mesh, Material* material, const struct aiScene* srcScene, const struct aiNode* meshNode); // parameter not good. this shouldn't be dependant on assimp
    ~Mesh();

    void Update(float dt);
    void Render(Device* device, const DirectX::XMMATRIX& matrix);

    const Bounds& GetBounds() const { return m_bounds; }

private:
    ShaderCode* m_vertexShaderCode;
    ShaderCode* m_pixelShaderCode;
    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;
    VertexLayout* m_layout; // shouldn't need to keep this if refcounting done properly
    VertexBuffer* m_vertexBuffer;
    IndexBuffer* m_indexBuffer;
    Material* m_material;
    unsigned int m_numVertices, m_numIndices;
    Bounds m_bounds;
    Skeleton* m_skeleton;

    MeshAnimator* m_meshAnim; // bare minimum this should be optional
};