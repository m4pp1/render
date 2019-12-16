#include "stdafx.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Device.h"

// geometry is a zig zag of orange segments wrapping a sphere
float* UnitSphere::CreateSphereVertices(int ySteps, int xSteps, const bool hemisphere, size_t& numVertices, bool includeUV0, size_t& structSize)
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

        static float* Write(float* buffer, bool includeUV0, float y, float x)
        {
            DirectX::XMFLOAT3 cart = Cart(y, x);

            *buffer++ = cart.x;
            *buffer++ = cart.y;
            *buffer++ = cart.z;

            if (includeUV0)
            {
                #if 1 // polar(ish) coordinates
                *buffer++ = y / ((float)M_PI * 2.0f);
                *buffer++ = -(sin(x) * 0.5f - 0.5f);
                #else
                *buffer++ = /(y / (float)M_PI);
                *buffer++ = 1.0f - ((x + (float)M_PI / 2.0f) / (float)M_PI);
                #endif
            }

            return buffer;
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

    size_t numFloatsPerVertex = includeUV0 ? 5 : 3;
    structSize = numFloatsPerVertex * sizeof(float);

    float* vertices = new float[numVertices * numFloatsPerVertex], *v = vertices;

    float halfPi = (float)M_PI_2;       // 90 degrees
    float pi = (float)M_PI;             // 180 degrees
    float twoPi = (float)pi * 2.0f;     // 360 degrees

    float yMax = hemisphere ? pi : twoPi;

    float yStep = yMax / (float)ySteps;
    float xStep = twoPi / (float)xSteps;

    // output top point
    v = CartesianHelp::Write(v, includeUV0, 0, halfPi);

    float x = halfPi - xStep;
    //ySteps = 1;
    float y = 0; 
    for(int yi = 0; yi < ySteps; ++yi, y += yStep)
    {
        float a = 0;

        // run left to right around sphere/hemisphere for one row
        for(int xi = 0; xi < xSteps/2 - 1; ++xi, x -= xStep)
        {
            v = CartesianHelp::Write(v, includeUV0, y + yStep / 2.0f, x);
            v = CartesianHelp::Write(v, includeUV0, y + yStep, x);
            //break;
        }

        // add point at pole, followed by a degenerate as we need to switch directions
        v = CartesianHelp::Write(v, includeUV0, 0, x);
        v = CartesianHelp::Write(v, includeUV0, 0, x);
        //break;
        x += xStep;
        // next row in revese direction
        for(int xi = 0; xi < xSteps/2 - 1; ++xi, x += xStep)
        {
            v = CartesianHelp::Write(v, includeUV0, y + yStep / 2.0f, x);
            v = CartesianHelp::Write(v, includeUV0, y, x);
        }

        // add point at other pole, again followed by a degenerate
        v = CartesianHelp::Write(v, includeUV0, 0, x);
        v = CartesianHelp::Write(v, includeUV0, 0, x);

        x -= xStep;
    }

    size_t numWrittenVertices = (v - vertices) / numFloatsPerVertex;
    assert(numWrittenVertices == numVertices);

    // admitting defeat trying to apply this transform in the above code, so a quick hack here
    DirectX::XMMATRIX xRot = DirectX::XMMatrixRotationX((float)-M_PI_2);
    for (v = vertices; v < vertices + numVertices * numFloatsPerVertex;)
    {
        DirectX::XMVECTOR vec = DirectX::XMLoadFloat3((const DirectX::XMFLOAT3*)v);
        vec = DirectX::XMVector4Transform(vec, xRot);
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)v, vec);
        v += 3;

        if (includeUV0)
            v += 2;
    }

    return vertices;
}

UnitSphere::UnitSphere(
    Device* device,
    const RasteriserStateSetup& rsSetup,
    const DepthStencilStateSetup& dsSetup,
    const BlendStateSetup& bsSetup,
    int ySteps, int xSteps, const bool hemisphere, 
    const bool inGBufferPass, 
    const bool hasTexCoord,
    const MaterialSetup* materialSetup,
    std::vector<std::string>* defines,
    const char* vertShaderFilename,
    const char* fragShaderFilename)
{
    const bool includeUV = (materialSetup && hasTexCoord);

    size_t numVertices, numVertexBytes;
    float* vertices = CreateSphereVertices(ySteps, xSteps, hemisphere, numVertices, includeUV, numVertexBytes);

    vertShaderFilename = vertShaderFilename ? vertShaderFilename : "SimpleVertex.hlsl";
    fragShaderFilename = fragShaderFilename ? fragShaderFilename : "SimplePixel.hlsl";

    ShaderCodeSetup vertexSetup(ShaderType_Vert, vertShaderFilename, materialSetup ? &materialSetup->GetDefines(ShaderType_Vert) : nullptr);
    ShaderCodeSetup pixelSetup (ShaderType_Frag, fragShaderFilename, materialSetup ? &materialSetup->GetDefines(ShaderType_Frag) : nullptr); // nb. if no defines, will just fill with white
    
    if (inGBufferPass) // output normals etc, otherwise set to false for rendering afterwards (unlit)
    {
        vertexSetup.AddDefine("USE_POSITION_AS_NORMAL", "1");
        //wtf:vertexSetup.AddDefine("DEFERRED_LIGHTING", "1");

        pixelSetup.AddDefine("USE_POSITION_AS_NORMAL", "1");
        //wtf:pixelSetup.AddDefine("DEFERRED_LIGHTING", "1"); // this is pretty weird to be fair, we don't want LIGHTING (vertices to be lit), but we do want it to output all the other channels (normal etc)
        // ^^ TODO: that can't be right

        if (defines)
        {
            for (std::vector<std::string>::const_iterator iter = defines->begin(); iter != defines->end(); ++iter)
            {
                vertexSetup.AddDefine(iter->c_str(), "1");
                pixelSetup.AddDefine(iter->c_str(), "1");
            }
        }
    }

    std::shared_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::shared_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    size_t layoutSize = 0;

    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSize += sizeof(DirectX::XMFLOAT3);

    if (includeUV)
    {
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        layoutSize += sizeof(DirectX::XMFLOAT2);
    }

    std::shared_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == layoutSize);

#if 0
    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());
#else
    PipelineStateSetup pipelineStateSetup(
        vertexShaderCode,
        pixelShaderCode,
        layout,
        DeviceTopology_TriStrip);
    pipelineStateSetup.m_rasterisation = rsSetup;
    pipelineStateSetup.m_depthStencil = dsSetup;
    pipelineStateSetup.m_defaultBlend = bsSetup;

    m_pipeline = device->CreatePipelineState(ResourceName("UnitSphere"), pipelineStateSetup);
#endif

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("sphereVB"), vertices, (UINT)numVertexBytes, (UINT)numVertices, layout.get(), false);

    m_numVertices = numVertices;

    delete[] vertices;

    m_material = MaterialManager::GetAndAddRef(materialSetup->m_name);
    if (!m_material)
        m_material = MaterialManager::Alloc(m_pipeline, *materialSetup);
}

// note: releasing the material is left up to the caller
UnitSphere::~UnitSphere()
{
    delete m_vertexBuffer;

#if 0
    delete m_vertexShader;
    delete m_pixelShader;
#else
    if (m_material)
        MaterialManager::Free(m_material);

    delete m_pipeline;
#endif
}

void UnitSphere::Render(Device* device, const DirectX::XMMATRIX& matrix)
{
    device->SetObjectRenderData(ObjectRenderData(matrix));

    device->SetPipelineState(m_pipeline);

#if 0
    device->SetVertexShader(m_vertexShader);
    device->SetPixelShader(m_pixelShader);
#endif
    device->SetVertexBuffer(m_vertexBuffer);
#if 0
    device->SetTopology(DeviceTopology_TriStrip);
#else
#endif

    if (m_material)
    {
        //m_material->PreRender(device);
        device->SetMaterial(m_material);
    }
    
    device->Draw((UINT)m_numVertices, 0);

    /*if (m_material)
        m_material->PostRender(device);*/ // TODO: PopMaterial
}
