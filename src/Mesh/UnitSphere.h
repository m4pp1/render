#include "stdafx.h"
#pragma once

class Device;
class VertexBuffer;
class VertexShader;
class PixelShader;

class UnitSphere
{
public:
    static DirectX::XMFLOAT3* CreateSphereVertices(int ySteps, int xSteps, const bool hemisphere, size_t& numVertices);

    UnitSphere(Device* device, int ySteps, int xSteps, const bool hemisphere, const bool inGBufferPass);
    ~UnitSphere();

    void Render(Device* device, const DirectX::XMMATRIX& matrix);
private:
    VertexBuffer* m_vertexBuffer;

    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;
    size_t m_numVertices;
};
