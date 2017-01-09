#include "stdafx.h"
#include "Mesh/UnitSphere.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"
#include "Shader/ShaderCode.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Device.h"

// TODO: why in degrees?!
UnitSphere::UnitSphere(Device* device, int ySteps, int xSteps, const bool hemisphere, const bool inGBufferPass)
{
    struct CartHelp
    {
        static DirectX::XMFLOAT3 Cart(const float y, const float x)
        {
            DirectX::XMFLOAT3 ret;

            ret.x = cosf(y) * fabsf(cosf(x));
            ret.y = sinf(y) * fabsf(cosf(x));
            ret.z = sinf(x);

            return ret;
        }
    };

    // we run back and forth in seperate loops, so must be even
    // then divide by two to account for this
    assert(ySteps % 2 == 0); 
    ySteps /= 2;

    if (hemisphere)
        xSteps /= 2;

    int xIter = (xSteps / 2) - 1;
    int numVertices = ((xIter * 2) + 1) * (ySteps * 2) + 1;

    DirectX::XMFLOAT3* vertices = new DirectX::XMFLOAT3[numVertices], *v = vertices;

    float halfPi = (float)M_PI_2;       // 90 degrees
    float pi = (float)M_PI;             // 180 degrees
    float twoPi = (float)pi * 2.0f;     // 360 degrees

    float yMax = hemisphere ? pi : twoPi;

    float yStep = twoPi / (float)ySteps;
    float xStep = twoPi / (float)xSteps;

    // output top point
    *v++ = DirectX::XMFLOAT3(0, 0, 1.0f);

    for (float y = 0.0f; y < yMax; y += yStep)
    {
        DirectX::XMFLOAT3 cartV;

        // run left to right around sphere/hemisphere for one row
        for (float x = halfPi - xStep; x > -halfPi; x -= xStep)
        {
            *v++ = CartHelp::Cart(y + yStep / 2.0f, x);
            *v++ = CartHelp::Cart(y + yStep, x);
        }

        // add degenerate
        *v++ = DirectX::XMFLOAT3(0, 0, -1.0f);

        // next row in revese direction
        for (float x = -halfPi + xStep; x < halfPi; x += xStep)
        {
            *v++ = CartHelp::Cart(y, x);
            *v++ = CartHelp::Cart(y + yStep / 2.0f, x);
        }
        
        // add degenerate
        *v++ = DirectX::XMFLOAT3(0, 0, 1.0f);
    }

    size_t numWrittenVertices = v - vertices;
    assert(numWrittenVertices == numVertices);

    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl"); // nb. no defines, so will just fill with white

    if (inGBufferPass) // output normals etc, otherwise set to false for rendering afterwards (unlit)
    {
        vertexSetup.AddDefine("USE_POSITION_AS_NORMAL", "1");
        pixelSetup.AddDefine("USE_POSITION_AS_NORMAL", "1");
        pixelSetup.AddDefine("DEFERRED_LIGHTING", "1"); // this is pretty weird to be fair, we don't want LIGHTING (vertices to be lit), but we do want it to output all the other channels (normal etc)
    }

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(DirectX::XMFLOAT3));

    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("sphereVB"), vertices, (UINT)sizeof(DirectX::XMFLOAT3), numVertices, layout.get(), false);

    m_numVertices = numVertices;

    delete[] vertices;
}

UnitSphere::~UnitSphere()
{
    delete m_vertexBuffer;

    delete m_vertexShader;
    delete m_pixelShader;
}

void UnitSphere::Render(Device* device, const DirectX::XMMATRIX& matrix)
{
    device->SetPerObjectConstants(matrix);

    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
    device->SetVertexBuffer(m_vertexBuffer);
    device->SetTopology(Device::Topology_TriStrip);
    device->Draw((UINT)m_numVertices, 0);
}
