/*
 * see https://mynameismjp.wordpress.com/2010/04/30/a-closer-look-at-tone-mapping/
 * - HABLE is the john hable's (uncharted 2) setup. exposure and white balance
 *   both additions from the RenderMonkey scene here: http://filmicgames.com/archives/6
 *   i ended up with the values from here: http://frictionalgames.blogspot.co.uk/2012/09/tech-feature-hdr-lightning.html
 *   as MJP's seem to differ, giving quite a washed out look.
 *
 *   imo: most obviously this adds some toe, so we get nicer blacks and pretty much works as-is.
 *
 * - with it disabled, we use the set from STEVEM's reply to mjp's post
 *   decreasing the toe and shoulder values gives you more of each.
 *   reducing the the mid values (A and D) is a good starting point IMO, the maybe up B and C a bit
 *   he reckons he's managed to remove the pow(2.2), which i'm not actually
 *   doing anyway (though iirc the conversion from srgb/float buffers to the
 *   back buffer format does result in a pow(1/2.2)
 * 
 *   imo: this is a lot easier to tweak, though see above notes
 */

#include "stdafx.h"
#include "Feature/PostProcess/ToneMap.h"

#include "Feature/FullScreenEffect.h"
#include "Texture/TextureSampler.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"
#include "Buffer/ConstantBuffer.h"
#include "Device.h"

#include "Shader/ShaderCodeSetup.h"
#include "Shader/ShaderCode.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexBuffer.h"

#define HABLE

class Graph
{
public:
    Graph(Device* device, size_t maxNumValues)
    {
        ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl");

        vertexSetup.AddDefine("VERTEX_COLOURS", "1");
        pixelSetup.AddDefine("VERTEX_COLOURS", "1");

        vertexSetup.AddDefine("NO_VIEW_PROJECTION_TRANSFORM", "1");

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Colour, 0, VertexLayoutSetup::Format_Float4);
        std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(Vertex));

        m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
        m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

        m_numVertices = 4 + (maxNumValues - 1) * 2;
        m_vertexBuffer = Device::Get()->CreateVertexBuffer(ResourceName("GraphVB"), NULL, (UINT)sizeof(Vertex), (UINT)m_numVertices, layout.get(), true);
        m_values.reserve(maxNumValues);
    }

    ~Graph()
    {
        delete m_vertexBuffer;
        delete m_pixelShader;
        delete m_vertexShader;
    }

    void Set(const std::vector<float>& values)
    {
        m_values = values;
    }

    void Render(Device* device, DirectX::XMMATRIX matrix)
    {
        Vertex* buffer = (Vertex* )device->Map(m_vertexBuffer);

        // x axis
        buffer[0].position = DirectX::XMFLOAT3(0, 0, 0); buffer[0].colour = DirectX::XMFLOAT4(0, 0, 0, 0);
        buffer[1].position = DirectX::XMFLOAT3(1, 0, 0); buffer[1].colour = DirectX::XMFLOAT4(0, 0, 0, 0);
        // y axis
        buffer[2].position = DirectX::XMFLOAT3(0, 0, 0); buffer[2].colour = DirectX::XMFLOAT4(0, 0, 0, 0);
        buffer[3].position = DirectX::XMFLOAT3(0, 1, 0); buffer[3].colour = DirectX::XMFLOAT4(0, 0, 0, 0);

        buffer += 4;

        for (size_t i = 0; i < m_values.size() - 1; ++i)
        {
            for (size_t offset = 0; offset < 2; ++offset)
            {
                float x = (float)(i+offset) / (float)m_values.size();
                float y = m_values[i+offset];

                buffer[i*2+offset].position = DirectX::XMFLOAT3(x, y, 0);
                buffer[i*2+offset].colour = DirectX::XMFLOAT4(1, 1, 1, 1);
            }
        }

        device->Unmap(m_vertexBuffer);
        device->SetVertexBuffer(m_vertexBuffer);

        device->SetVertexShader(m_vertexShader);
        device->SetPixelShader(m_pixelShader);

        device->SetPerObjectConstants(matrix);

        device->SetTopology(Device::Topology_LineList);
        device->Draw((UINT)m_numVertices, 0);
    }

private:
    struct Vertex
    {
        DirectX::XMFLOAT3   position;
        DirectX::XMFLOAT4   colour;
    };

    std::vector<float> m_values;
    VertexShader* m_vertexShader;
    PixelShader* m_pixelShader;
    VertexBuffer* m_vertexBuffer;
    size_t m_numVertices;
};

const size_t ToneMapGraph_NumPoints = 64;

ToneMap::ToneMap(Device* device)
{
    std::vector<std::string> defines;
#ifdef HABLE
    defines.push_back("HABLE");
#endif
    m_effect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "ToneMapPixel.hlsl", defines);

    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName("ToneMapPCB"), NULL, sizeof(PixelConstantBufferData), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_textureSampler = device->CreateTextureSampler(samplerSetup);

#ifdef HABLE
    m_cbCopy.m_a = 0.22f;//0.15f;
    m_cbCopy.m_b = 0.3f;// 0.5f;
    m_cbCopy.m_c = 0.1f;
    m_cbCopy.m_d = 0.2f;
    m_cbCopy.m_e = 0.01f;// 0.02f;
    m_cbCopy.m_f = 0.3f;
    m_cbCopy.m_exposureBias = 2.0f;
    m_cbCopy.m_w = 11.2f;
#else
    m_cbCopy.m_a = 10.0f;
    m_cbCopy.m_b =  0.3f;
    m_cbCopy.m_c =  0.5f;
    m_cbCopy.m_d =  1.5f;
#endif

    RebuildPixelConstantBuffer();

#ifdef HABLE
    RegisterRangedFloat("PostProc.ToneMap.A", m_cbCopy.m_a, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.B", m_cbCopy.m_b, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.C", m_cbCopy.m_c, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.D", m_cbCopy.m_d, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.E", m_cbCopy.m_e, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.F", m_cbCopy.m_f, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.exposure", m_cbCopy.m_exposureBias, 0, 10);
    RegisterRangedFloat("PostProc.ToneMap.W", m_cbCopy.m_w, 0, 20);
#else
    RegisterRangedFloat("PostProc.ToneMap.A", m_cbCopy.m_a, 0, 10);
    RegisterRangedFloat("PostProc.ToneMap.B toe", m_cbCopy.m_b, 0, 2);
    RegisterRangedFloat("PostProc.ToneMap.C shoulder", m_cbCopy.m_c, 0, 2);
    RegisterRangedFloat("PostProc.ToneMap.D", m_cbCopy.m_d, 0.01f, 10);
#endif

    m_graph = new Graph(device, ToneMapGraph_NumPoints);
}

ToneMap::~ToneMap()
{
    delete m_graph;

    delete m_textureSampler;
    delete m_pixelConstantBuffer;
    delete m_effect;
}

void ToneMap::Render(Device* device, Texture* in, Texture* out)
{
    ScopedDebugEvent ev(device, "ToneMap");

    // render the tonemap curve
    RenderGraph(device);

    // buffers
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

    // outputs
    Texture* mrt[] = { out };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    // inputs
    device->SetPixelShaderResource(0, in, m_textureSampler);

    //
    m_effect->Render(device);
}

float ToneMap::Tone(float x) const
{
    float a = m_cbCopy.m_a;
    float b = m_cbCopy.m_b;
    float c = m_cbCopy.m_c;
    float d = m_cbCopy.m_d;
#ifdef HABLE
    float e = m_cbCopy.m_e;
    float f = m_cbCopy.m_f;
#endif

#ifdef HABLE
    return ((x*(a*x + c*b) + d*e) / (x*(a*x + b) + d*f)) - e / f;
#else
    return (x * (a * x + b)) / (x * (a * x + c) + d);
#endif
}

void ToneMap::RenderGraph(Device* device)
{
    std::vector<float> plot;
    for (size_t i = 0; i < ToneMapGraph_NumPoints; ++i)
    {
        float x = (float)i / (float)ToneMapGraph_NumPoints;
        float y = Tone(x);

        #ifdef HABLE
        y *= m_cbCopy.m_exposureBias;

        float whiteScale = 1.0f / Tone(m_cbCopy.m_w);
        y *= whiteScale;
        #endif

        plot.push_back(y);
    }
    m_graph->Set(plot);
    float graphScale = 0.2f;
    DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(graphScale, graphScale, 1.0f);
    matrix *= DirectX::XMMatrixTranslation(0.9f - graphScale, 0.9f - graphScale, 0.0f);
    m_graph->Render(device, matrix);
}

void ToneMap::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    PixelConstantBufferData* data = (PixelConstantBufferData*)device->Map(m_pixelConstantBuffer);
    memcpy(data, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_pixelConstantBuffer);
}
