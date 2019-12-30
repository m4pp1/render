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
 *
 * DYNAMIC_EXPOSURE define uses repeated downscaling of the render output to get the scene luminance,
 * we compare this against a baseline, then use it to contribute to an overall luminance scale
 * to simulate exposure (or the pupil size adjusting as we enter a light room from a dark one).
 * should probably also interpolate this, per CalcAdaptedLumPS () in http://www.xnainfo.com/content.php?content=28#download (beware: domain swatted!)
 */

#include "stdafx.h"
#include "Renderer/Feature/PostProcess/ToneMap.h"

#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Device.h"
#include "contrib/OpenEXR.IlmBase/Half/half.h"
#include "System/Log.h"
#include "System/Timer.h"


#define HABLE // else STEVEM (see header comment)
#define DYNAMIC_EXPOSURE // else simply use ExposureBias
//#define PROFILE_STAGING_BUFFER

class Graph
{
public:
    Graph(Device* device, size_t maxNumValues)
    {
        ShaderCodeSetup vertexSetup(ShaderType_Vert, "SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Frag, "SimplePixel.hlsl");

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

        device->SetObjectRenderData(ObjectRenderData(matrix));

        device->SetTopology(DeviceTopology_LineList);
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
    : m_tau(0.85f)
{
    std::vector<std::string> defines;
#ifdef HABLE
    defines.push_back("HABLE");
#endif
#ifdef DYNAMIC_EXPOSURE
    defines.push_back("DYNAMIC_EXPOSURE");
#endif
    m_effect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "ToneMapPixel.hlsl", defines);
    m_reduceEffect = new FullScreenEffect(device, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);
    m_adaptedLumEffect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "ToneMapCalcAdaptedLumPixel.hlsl", defines);

    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName("ToneMapPCB"), NULL, sizeof(PixelConstantBufferData), true);
    m_adaptedLumConstantBuffer = device->CreateConstantBuffer(ResourceName("ToneMapCalcAdaptedLumPCB"), NULL, sizeof(AdaptedLumPixelConstantBufferData), true);

    RebuildReduceTextures(device);
    m_adaptedLumTarget = device->CreateRenderTarget(ResourceName("adaptedLum"), 1, 1, 1, DeviceRenderTargetFormat_ARGB_Float);
    m_lastLowest = device->CreateRenderTarget(ResourceName("lastLowest"), 1, 1, 1, DeviceRenderTargetFormat_ARGB_Float);

    for(int i = 0; i < NumStagingTextures; ++i)
        m_readableAdaptedLumTarget[i] = device->CreateStagingTextureToRead(m_adaptedLumTarget);
    m_stagingFrame = 0;

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_textureSampler = device->CreateTextureSampler(samplerSetup, 1);

    m_cbCopy.m_maxLum = 0.65f;
    m_cbCopy.m_lumContribution = 0.5f;
#ifdef HABLE
    m_cbCopy.m_a = 0.22f;//0.15f;
    m_cbCopy.m_b = 0.3f;// 0.5f;
    m_cbCopy.m_c = 0.1f;
    m_cbCopy.m_d = 0.2f;
    m_cbCopy.m_e = 0.01f;// 0.02f;
    m_cbCopy.m_f = 0.3f;
    m_cbCopy.m_exposureBias = 1.5f;//2.0f;
    m_cbCopy.m_w = 11.2f;
#else
    m_cbCopy.m_a = 10.0f;
    m_cbCopy.m_b =  0.3f;
    m_cbCopy.m_c =  0.5f;
    m_cbCopy.m_d =  1.5f;
#endif

    RebuildPixelConstantBuffer();

    RegisterRangedFloat("PostProc.ToneMap.MaxLum (maximum luminance to divide calculated luminance by)", m_cbCopy.m_maxLum, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.LumContrib (how much calculated luminance contributes to exposure)", m_cbCopy.m_lumContribution, 0, 1);
#ifdef HABLE
    RegisterRangedFloat("PostProc.ToneMap.A", m_cbCopy.m_a, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.B", m_cbCopy.m_b, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.C", m_cbCopy.m_c, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.D", m_cbCopy.m_d, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.E", m_cbCopy.m_e, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.F", m_cbCopy.m_f, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.exposure (global multiplier)", m_cbCopy.m_exposureBias, 0, 10);
    RegisterRangedFloat("PostProc.ToneMap.W (white point)", m_cbCopy.m_w, 0, 20);
#else
    RegisterRangedFloat("PostProc.ToneMap.A", m_cbCopy.m_a, 0, 10);
    RegisterRangedFloat("PostProc.ToneMap.B toe", m_cbCopy.m_b, 0, 2);
    RegisterRangedFloat("PostProc.ToneMap.C shoulder", m_cbCopy.m_c, 0, 2);
    RegisterRangedFloat("PostProc.ToneMap.D", m_cbCopy.m_d, 0.01f, 10);
#endif

    RegisterRangedFloat("PostProc.ToneMap.Tau (luminance adaption rate)", m_tau, 0, 1);

    m_graph = new Graph(device, ToneMapGraph_NumPoints);
}

ToneMap::~ToneMap()
{
    delete m_graph;

    delete m_textureSampler;

    delete m_pixelConstantBuffer;
    delete m_adaptedLumConstantBuffer;

    delete m_effect;
    delete m_reduceEffect;
    delete m_adaptedLumEffect;

    for (size_t i = 0; i < m_reduceTextures.size(); ++i)
        TextureManager::Free(m_reduceTextures[i]);
    TextureManager::Free(m_lastLowest);
    for(int i = 0; i < NumStagingTextures; ++i)
        TextureManager::Free(m_readableAdaptedLumTarget[i]);
    TextureManager::Free(m_adaptedLumTarget);
}

void ToneMap::SetLumContrib(float value)
{
    m_cbCopy.m_lumContribution = value;
    RebuildPixelConstantBuffer();
}

void ToneMap::Render(Device* device, Texture* in, Texture* out)
{
    ScopedDebugEvent ev(device, "ToneMap");

    // render the tonemap curve
    {
        ScopedDebugEvent ev(device, "Graph");

        RenderGraph(device);
    }

    // repeatedly reduce until we get to a 1x1
    {
        ScopedDebugEvent ev(device, "Downscale");

        Downscale(device, in);
    }

    // adapt luminance over time
    {
        ScopedDebugEvent ev(device, "Adapt Lum");

        AdaptedLumPixelConstantBufferData* cbData = (AdaptedLumPixelConstantBufferData*)device->Map(m_adaptedLumConstantBuffer);
        cbData->m_dt = 1.0f / 60.0f; // HACK!
        cbData->m_tau = m_tau;
        device->Unmap(m_adaptedLumConstantBuffer);
        
        device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_adaptedLumConstantBuffer);

        Texture* mrt[] = { m_adaptedLumTarget };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        device->SetPixelShaderResource(0, m_reduceTextures[m_reduceTextures.size() - 1], m_textureSampler);
        device->SetPixelShaderResource(1, m_lastLowest, m_textureSampler);

        m_adaptedLumEffect->Render(device);
    }

    // apply tonemapping
    {
        ScopedDebugEvent ev(device, "ToneMap");

        device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

        Texture* mrt[] = { out };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        device->SetPixelShaderResource(0, in, m_textureSampler);
        device->SetPixelShaderResource(1, m_adaptedLumTarget, m_textureSampler);

        m_effect->Render(device);
    }

    // copy adapted lum to last frame
    {
        ScopedDebugEvent ev(device, "Update last");

        Texture* mrt[] = { m_lastLowest };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        //device->SetPixelShaderResource(0, m_reduceTextures[m_reduceTextures.size() - 1], m_textureSampler);
        device->SetPixelShaderResource(0, m_adaptedLumTarget, m_textureSampler);

        device->RenderFullScreenShader(Device::FullScreenShader_Copy);
    }

    // copy to a readable target
    {
        int writeFrame = m_stagingFrame % NumStagingTextures;
        device->CopyTexture(m_adaptedLumTarget, m_readableAdaptedLumTarget[writeFrame], false);
        m_stagingFrame++;
    }
}

void ToneMap::Downscale(Device* device, Texture* input)
{
    for (size_t i = 0; i < m_reduceTextures.size(); ++i)
    {
        Texture* output = m_reduceTextures[i];

        // prepare vertex buffer
        VertexBuffer* quadVB = m_reduceEffect->GetVertexBuffer();
        FullScreenEffect::QuadVertex* v = (FullScreenEffect::QuadVertex*)device->Map(quadVB);

        float xstep = 1.0f / std::max(1.0f, (float)( input->GetWidth()  ));
        float ystep = 1.0f / std::max(1.0f, (float)( input->GetHeight() ));
        float xmin = xstep / 2.0f, xmax = 1.0f - xstep / 2.0f;
        float ymin = ystep / 2.0f, ymax = 1.0f - ystep / 2.0f;

        v[0].m_position = DirectX::XMFLOAT2(-1,   -1);
        v[0].m_texCoord = DirectX::XMFLOAT2(xmin, ymax);

        v[1].m_position = DirectX::XMFLOAT2(-1,    1);
        v[1].m_texCoord = DirectX::XMFLOAT2(xmin, ymin);

        v[2].m_position = DirectX::XMFLOAT2( 1,   -1);
        v[2].m_texCoord = DirectX::XMFLOAT2(xmax, ymax);

        v[3].m_position = DirectX::XMFLOAT2( 1,    1);
        v[3].m_texCoord = DirectX::XMFLOAT2(xmax, ymin);

        device->Unmap(quadVB);

        // inputs and outputs
        Texture* targets[] = { output };
        device->SetRenderTargets(targets, ARRAY_SIZE(targets), NULL);

        device->SetPixelShaderResource(0, input, m_textureSampler);

        // render
        m_reduceEffect->Render(device);

        // next
        input = output;
    }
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
    #ifdef PROFILE_STAGING_BUFFER
    Timer timer;
    float mapTime, updateTime, unmapTime, setTime, renderTime;
    bool updated = false;
    #endif

    float lum = 1.0f;

    if (m_stagingFrame >= NumStagingTextures)
    {
        int readFrame = (m_stagingFrame - (NumStagingTextures)) % NumStagingTextures;
        Texture* readableAdaptedLumTarget = m_readableAdaptedLumTarget[readFrame];

        #ifdef PROFILE_STAGING_BUFFER
        updated = true;
        #endif

        // map it, so it's readable and convert the half16 to floats
        UINT rowPitch, depthPitch;
        unsigned short* lumBytes = (unsigned short*)device->Map(readableAdaptedLumTarget, 0, true, false, &rowPitch, &depthPitch);
        #ifdef PROFILE_STAGING_BUFFER
        mapTime = timer.Update();
        #endif
        float f[4];
        for (unsigned int i = 0; i < 4; ++i, lumBytes)
        {
            half h;
            h.setBits(lumBytes[i]);
            f[i] = h;
        }
        #ifdef PROFILE_STAGING_BUFFER
        updateTime = timer.Update();
        #endif
        device->Unmap(readableAdaptedLumTarget, 0);
        #ifdef PROFILE_STAGING_BUFFER
        unmapTime = timer.Update();
        #endif

        // replicate the lum conversion done in the shader
        DirectX::XMFLOAT3 LUM_CONVERT = DirectX::XMFLOAT3(0.299f, 0.587f, 0.114f);
        DirectX::XMVECTOR lumVec = DirectX::XMLoadFloat3(&LUM_CONVERT);
        DirectX::XMVECTOR adaptedLumRGB = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(f[0], f[1], f[2]));
        DirectX::XMVECTOR outVec = DirectX::XMVector3Dot(lumVec, adaptedLumRGB);
        DirectX::XMStoreFloat(&lum, outVec);

        lum = std::min(1.0f, lum);
        lum = (lum * m_cbCopy.m_lumContribution) + (1.0f - m_cbCopy.m_lumContribution);
    }

    std::vector<float> plot;
    for (size_t i = 0; i < ToneMapGraph_NumPoints; ++i)
    {
        float x = (float)i / (float)ToneMapGraph_NumPoints;
        float y = Tone(x) * lum;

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

    #ifdef PROFILE_STAGING_BUFFER
    setTime = timer.Update();
    #endif
    m_graph->Render(device, matrix);

    #ifdef PROFILE_STAGING_BUFFER
    renderTime = timer.Update();

    if (updated)
        Log("Graph.Render() mapTime=%.04f, updateTime=%.04f, unmapTime=%.04f, setTime=%.04f, renderTime=%.04f\n", mapTime, updateTime, unmapTime, setTime, renderTime);
    #endif
}

void ToneMap::RebuildReduceTextures(Device* device)
{
    m_reduceTextures.clear();

    DeviceRenderTargetFormat format = DeviceRenderTargetFormat_ARGB_Float;

    unsigned int minDim = std::min(device->GetWidth(), device->GetHeight());
    unsigned int numReduce = 1;
    while ((1U << numReduce) < minDim)
        numReduce++;

    unsigned int w = 1 << numReduce;
    unsigned int h = 1 << numReduce;
    while(true)
    {
        w = std::max(1U, w / 2U);
        h = std::max(1U, h / 2U);

        Texture* texture = device->CreateRenderTarget(ResourceName("TMReduce"), w, h, 1, format);
        m_reduceTextures.push_back(texture);

        if (w == 1 && h == 1)
            break;
    }
}

void ToneMap::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    PixelConstantBufferData* data = (PixelConstantBufferData*)device->Map(m_pixelConstantBuffer);
    memcpy(data, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_pixelConstantBuffer);
}
