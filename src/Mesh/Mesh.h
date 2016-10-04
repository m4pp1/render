#pragma once
#include "stdafx.h"

class Mesh
{
public:
    Mesh(class Device* device, const struct aiMesh* mesh, class Material* material); // parameter not good. this shouldn't be dependant on assimp
    ~Mesh();

    void Render(class Device* device, const DirectX::XMFLOAT4X4& matrix);

private:
    class ShaderCode* m_vertexShaderCode;
    class ShaderCode* m_pixelShaderCode;
    struct ID3D11VertexShader* m_vertexShader;
    struct ID3D11PixelShader* m_pixelShader;
    struct ID3D11InputLayout* m_layout; // shouldn't need to keep this if refcounting done properly
    class VertexBuffer* m_vertexBuffer;
    struct ID3D11Buffer* m_indexBuffer;
    class Material* m_material;
    unsigned int m_numVertices, m_numIndices; // temp
};