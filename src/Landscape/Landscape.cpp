#include "stdafx.h"
#include "Landscape/Landscape.h"

#include "Landscape/Terrain.h"
#include "Landscape/Water.h"
#include "Texture/TextureManager.h"
#include "Texture/TextureSampler.h"
#include "Buffer/ConstantBuffer.h"
#include "State/RasteriserState.h"
#include "State/DepthStencilState.h"
#include "Mesh/UnitSphere.h"
#include "System/FileSystem.h"
#include "Device.h"

//#define DEBUG_SKY

Landscape::Landscape(Device* device, const char* heightMap, const char* seaMask)
    : m_scale(20.0f)
    , m_heightScale(1.0f)
    , m_skyScale(2.0f)
{
    // textures
    m_heightTexture = TextureManager::Load(heightMap, false, true);
    m_roughnessTexture = TextureManager::Load(seaMask, false, true);

#if 0//def DEBUG_SKY
    m_skyTexture = TextureManager::Load("rgGradient.png", false, false);
#else
    m_skyTexture = TextureManager::Load("sky_daytime_blue.jpg", false, false);
#endif

    // samplers
    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_sampler = device->CreateTextureSampler(samplerSetup);

    // constant buffers
    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName("LandscapeVCB"), NULL, sizeof(VertexCB), true);

    m_vertexCBCopy.m_underSeaThreshold = 0.15f;

    RebuildConstantBuffers();

    // rasteriser states
    RasteriserStateSetup rsSetup;
    rsSetup.m_cullMode = CullMode_Front;

    m_skyRasteriserState = device->CreateRasteriserState(ResourceName("skyRS"), rsSetup);

    // depth stencil states: don't write 0x80 to stencil, as we normally would
    // skybox should be unlit
    DepthStencilStateSetup dssSetup;
    dssSetup.m_depthTest = false;
    dssSetup.m_stencilWrite = false;
    m_skyDepthStencilState = device->CreateDepthStencilState(ResourceName("SkyDSS"), dssSetup);

    // components
    m_terrain = new Terrain(device);
    m_water = new Water(device);
    m_sky = new UnitSphere(device, 32, 32, false, true, m_skyTexture);

    // tweakables
    RegisterRangedFloat("Landscape.XZScale", m_scale, 0.5f, 50.0f);
    RegisterRangedFloat("Landscape.YScale", m_heightScale, 0.5f, 4.0f);
    RegisterRangedFloat("Landscape.UnderSeaTheshold", m_vertexCBCopy.m_underSeaThreshold, 0.5f, 4.0f);
}

Landscape::~Landscape()
{
    delete m_skyRasteriserState;
    delete m_skyDepthStencilState;
    delete m_sky;

    delete m_vertexConstantBuffer;

    delete m_sampler;

    delete m_terrain;
    delete m_water;

    TextureManager::Free(m_skyTexture);
    TextureManager::Free(m_heightTexture);
    TextureManager::Free(m_roughnessTexture);
}

void Landscape::Update(const float dt)
{
    m_water->Update(dt);
}

void Landscape::RenderCommon(Device* device)
{
    DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(m_scale, m_heightScale, m_scale);
    device->SetPerObjectConstants(scaleMatrix);

    device->SetVertexShaderResource(0, m_heightTexture, m_sampler);
    device->SetVertexShaderResource(1, m_roughnessTexture, m_sampler);

    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_LandscapeShared, m_vertexConstantBuffer);
}

void Landscape::RenderSky(Device* device)
{
    ScopedDebugEvent marker(device, "Sky");

    float scale = m_scale * m_skyScale;

    device->PushDepthStencilState(m_skyDepthStencilState, 0);

#ifdef DEBUG_SKY
    scale = 10.0f;
    DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(scale, scale, scale);

    m_sky->Render(device, matrix);
#else
    DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(scale, scale, scale);
    //matrix *= DirectX::XMMatrixRotationX((float)M_PI / 2.0f);
    matrix *= DirectX::XMMatrixTranslation(0, -m_scale * 0.5f, 0);

    device->PushRasteriserState(m_skyRasteriserState);
    m_sky->Render(device, matrix);
    device->PopRasteriserState();
#endif

    device->PopDepthStencilState();
}

void Landscape::RenderTerrain(Device* device)
{
    RenderCommon(device);
    m_terrain->Render(device);
}

void Landscape::RenderWater(Device* device)
{
    RenderCommon(device);
    m_water->Render(device);
}

void Landscape::RebuildConstantBuffers()
{
    Device* device = Device::Get();

    VertexCB* vcb = (VertexCB*)device->Map(m_vertexConstantBuffer);
    memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    device->Unmap(m_vertexConstantBuffer);
}

void Landscape::RebuildAllShaders(Device* device)
{
    m_terrain->RebuildAllShaders(device);
    m_water->RebuildAllShaders(device);
}
