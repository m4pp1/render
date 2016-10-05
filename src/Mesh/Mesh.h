#pragma once
#include "stdafx.h"

class ShaderCode;
class VertexShader;
class VertexLayout;
class PixelShader;
class VertexBuffer;
class IndexBuffer;
class Material;

class Mesh
{
public:
    Mesh(class Device* device, const struct aiMesh* mesh, class Material* material); // parameter not good. this shouldn't be dependant on assimp
    ~Mesh();

    void Render(class Device* device, const DirectX::XMFLOAT4X4& matrix);

private:
    ShaderCode* m_vertexShaderCode;
    ShaderCode* m_pixelShaderCode;
    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;
    VertexLayout* m_layout; // shouldn't need to keep this if refcounting done properly
    VertexBuffer* m_vertexBuffer;
    IndexBuffer* m_indexBuffer;
    Material* m_material;
    unsigned int m_numVertices, m_numIndices; // temp
};