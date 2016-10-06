#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#pragma once

class Device;

class Scene
{
public:
    Scene();
    ~Scene();

    void Update();
    void Render(Device* device);

private:

    void Import(const char* filename);
    void Import(const char* filename, const struct aiScene* scene);
    void Import(const char* filename, const struct aiScene* srcScene, const struct aiNode* srcNode, SceneObject* dstParent);

    SceneObject* m_root;

    class ShaderCode* m_vertexShaderCode;
    class ShaderCode* m_pixelShaderCode;
    struct ID3D11VertexShader* m_vertexShader;
    struct ID3D11PixelShader* m_pixelShader;
    struct ID3D11InputLayout* m_layout;
    class VertexBuffer* m_vertexBuffer;
};