#include "stdafx.h"
#pragma once

class Scene
{
public:
    Scene(class Device* device);
    ~Scene();

    void Update();

private:
    class Device* m_device;

    class ShaderCode* m_vertexShaderCode;
    class ShaderCode* m_pixelShaderCode;
    struct ID3D11VertexShader* m_vertexShader;
    struct ID3D11PixelShader* m_pixelShader;
    struct ID3D11InputLayout* m_layout;
    class VertexBuffer* m_vertexBuffer;
};