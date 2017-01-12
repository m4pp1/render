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

private:
    VertexShader* 	m_vertexShader;
    PixelShader*	m_pixelShader;
    VertexBuffer*	m_vertexBuffer;
};
