#include "stdafx.h"
#pragma once

class Device;
class VertexShader;
class PixelShader;
class VertexBuffer;

class FullScreenEffect
{
public:
    FullScreenEffect(Device* device, const std::string& vertexShaderName, const std::string& pixelShaderName, const std::vector<std::string>& defines);
    ~FullScreenEffect();
       
    void Render(Device* device);

    VertexBuffer* GetVertexBuffer() { return m_vertexBuffer; }
    static void RebuildAllShaders(Device* device);

public:
    struct QuadVertex
    {
        static const unsigned int Num = 4;

        DirectX::XMFLOAT2   m_position;
        DirectX::XMFLOAT2   m_texCoord;
    };

    static QuadVertex s_quadVertexBuffer[QuadVertex::Num];

private:
    VertexShader* 	m_vertexShader;
    PixelShader*	m_pixelShader;
    VertexBuffer*	m_vertexBuffer;
};
