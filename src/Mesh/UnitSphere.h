#include "stdafx.h"
#pragma once

class Device;
class VertexBuffer;
class VertexShader;
class PixelShader;
class Texture;
class TextureSampler;

class UnitSphere
{
public:
    static float* CreateSphereVertices(int ySteps, int xSteps, const bool hemisphere, size_t& numVertices, bool includeUV0);

    UnitSphere(Device* device, int ySteps, int xSteps, const bool hemisphere, const bool inGBufferPass, Texture* diffuseTexture = NULL);
    ~UnitSphere();

    void Render(Device* device, const DirectX::XMMATRIX& matrix);
private:
    Texture* m_texture;
    TextureSampler* m_sampler;

    VertexBuffer* m_vertexBuffer;

    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;
    size_t m_numVertices;
};
