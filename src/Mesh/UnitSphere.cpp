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

// geometry is a zig zag of orange segments wrapping a sphere
DirectX::XMFLOAT3* UnitSphere::CreateSphereVertices(int ySteps, int xSteps, const bool hemisphere, size_t& numVertices)
{
    struct CartesianHelp
    {
        static DirectX::XMFLOAT3 Cart(float y, float x)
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
        ySteps /= 2;

    int xIter = (xSteps / 2) - 1;
    numVertices = ((xIter * 2) + 2) * (ySteps * 2) + 1;

    DirectX::XMFLOAT3* vertices = new DirectX::XMFLOAT3[numVertices], *v = vertices;

    float halfPi = (float)M_PI_2;       // 90 degrees
    float pi = (float)M_PI;             // 180 degrees
    float twoPi = (float)pi * 2.0f;     // 360 degrees

    float yMax = hemisphere ? pi : twoPi;

    float yStep = yMax / (float)ySteps;
    float xStep = twoPi / (float)xSteps;

    // output top point
    *v++ = CartesianHelp::Cart(0, halfPi);

    float x = halfPi - xStep;

    float y = 0; 
    for(int yi = 0; yi < ySteps; ++yi, y += yStep)
    {
        float a = 0;

        // run left to right around sphere/hemisphere for one row
        for(int xi = 0; xi < xSteps/2 - 1; ++xi, x -= xStep)
        {
            *v++ = CartesianHelp::Cart(y + yStep / 2.0f, x);
            *v++ = CartesianHelp::Cart(y + yStep, x);
        }

        // add point at pole, followed by a degenerate as we need to switch directions
        *v++ = CartesianHelp::Cart(x, -halfPi);
        *v++ = CartesianHelp::Cart(x, -halfPi);

        x += xStep;
        // next row in revese direction
        for(int xi = 0; xi < xSteps/2 - 1; ++xi, x += xStep)
        {
            *v++ = CartesianHelp::Cart(y + yStep / 2.0f, x);
            *v++ = CartesianHelp::Cart(y, x);
        }

        // add point at other pole, again followed by a degenerate
        *v++ = CartesianHelp::Cart(x, halfPi);
        *v++ = CartesianHelp::Cart(x, halfPi);

        x -= xStep;
    }

    size_t numWrittenVertices = v - vertices;
    assert(numWrittenVertices == numVertices);

    // admitting defeat trying to apply this transform in the above code, so a quick hack here
    DirectX::XMMATRIX xRot = DirectX::XMMatrixRotationX((float)-M_PI_2);
    for (v = vertices; v < vertices + numVertices; ++v)
    {
        DirectX::XMVECTOR vec = DirectX::XMLoadFloat3((const DirectX::XMFLOAT3*)v);
        vec = DirectX::XMVector4Transform(vec, xRot);
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)v, vec);
    }

    return vertices;
}

UnitSphere::UnitSphere(Device* device, int ySteps, int xSteps, const bool hemisphere, const bool inGBufferPass)
{
    size_t numVertices;
    DirectX::XMFLOAT3* vertices = CreateSphereVertices(ySteps, xSteps, hemisphere, numVertices);

    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl"); // nb. no defines, so will just fill with white

    if (inGBufferPass) // output normals etc, otherwise set to false for rendering afterwards (unlit)
    {
        vertexSetup.AddDefine("USE_POSITION_AS_NORMAL", "1");
        pixelSetup.AddDefine("USE_POSITION_AS_NORMAL", "1");
        pixelSetup.AddDefine("DEFERRED_LIGHTING", "1"); // this is pretty weird to be fair, we don't want LIGHTING (vertices to be lit), but we do want it to output all the other channels (normal etc)
        // ^^ TODO: that can't be right
    }

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(DirectX::XMFLOAT3));

    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("sphereVB"), vertices, (UINT)sizeof(DirectX::XMFLOAT3), (UINT)numVertices, layout.get(), false);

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
