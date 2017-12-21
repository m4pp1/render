#include "stdafx.h"
#include "Landscape/Landscape.h"

#include "Landscape/Terrain.h"
#include "Landscape/Water.h"
#include "Feature/PostProcess/PostProcessStack.h"
#include "Feature/PostProcess/PostProcess.h"
#include "Texture/TextureManager.h"
#include "Texture/TextureSampler.h"
#include "Buffer/ConstantBuffer.h"
#include "State/DepthStencilState.h"
#include "Mesh/UnitSphere.h"
#include "System/FileSystem.h"
#include "Device.h"

#include "Material/MaterialSetup.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"

//#define DEBUG_SKY

class WaterPostProcess : public PostProcess
{
public:
	WaterPostProcess(Landscape* landscape, Water* water)
		: m_landscape(landscape)
		, m_water(water)
	{
	}

	virtual const char* GetName() const { return "Water"; }

	virtual void Render(Device* device, Texture* source, Texture* target)
	{
		m_landscape->RenderCommon(device);
		m_water->Render(device, source, target);
	}

private:
	Landscape* m_landscape;
	Water* m_water;
};

Landscape::Landscape(Device* device, const char* heightMap, const char* seaMask)
    : m_scale(20.0f)
    , m_heightScale(1.0f)
    , m_skyScale(2.0f)
    , m_sunDistance(25.0f)
    , m_sunHeightBodge(0.7f)
    , m_sunScale(0.25f)
    , m_sunLuma(500.0f)
{
    // textures
    m_heightTexture = TextureManager::Load(heightMap, false, true);
    m_roughnessTexture = TextureManager::Load(seaMask, false, true);

    // samplers
    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_sampler = device->CreateTextureSampler(samplerSetup);

    // states
    DepthStencilStateSetup dssSetup;
    dssSetup.m_depthTest = false;
    dssSetup.m_stencilWrite = false;
    m_skyDepthStencilState = device->CreateDepthStencilState(ResourceName("SkyDSS"), dssSetup);

    // sky material
    MaterialSetup matSetup;
    matSetup.m_name = "LandscapeSky";
#ifdef DEBUG_SKY
#else
    matSetup.m_cullMode = CullMode_Front;
#endif

    m_skyMaterial = MaterialManager::Alloc(matSetup);

    TextureSetup texSetup;
#if 0//def DEBUG_SKY
    texSetup.m_path = "rgGradient.png";
#else
    texSetup.m_path = "sky_daytime_blue.jpg";
#endif

    m_skyMaterial->SetMaterialSlotData(MaterialSlotID_Diffuse0, texSetup);
    m_skyMaterial->UpdateConstantBufferDataFromCache();

    // sun material
    matSetup.m_name = "Sun";
    matSetup.m_cullMode = CullMode_Back;
    m_sunMaterial = MaterialManager::Alloc(matSetup);

    texSetup.m_path = "sun.jpg";

    std::vector<std::string> sunDefines;
    sunDefines.push_back("OBJECT_COLOUR");

    m_sunMaterial->SetMaterialSlotData(MaterialSlotID_Diffuse0, texSetup);
    m_sunMaterial->GetPixelConstantBufferCache()->m_matDiffuseColour = DirectX::XMFLOAT4(m_sunLuma, m_sunLuma, m_sunLuma, 1.0f);
    m_sunMaterial->UpdateConstantBufferDataFromCache();

    // constant buffers
    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName("LandscapeVCB"), NULL, sizeof(VertexCB), true);

    m_vertexCBCopy.m_underSeaThreshold = 0.15f;

    RebuildConstantBuffers();

    // components
    m_terrain = new Terrain(device);
    m_water = new Water(device);

	m_waterPostProcess = new WaterPostProcess(this, m_water);
	device->AddPostProcess(m_waterPostProcess, 0, 2); // add after tonemap & toon (tbh shouldn't really be a post-process)

	m_sky = new UnitSphere(device, 32, 32, false, true, m_skyMaterial);
    m_sun = new UnitSphere(device, 32, 32, false, true, m_sunMaterial, &sunDefines);

    // tweakables
    RegisterRangedFloat("Landscape.XZScale", m_scale, 0.5f, 50.0f);
    RegisterRangedFloat("Landscape.YScale", m_heightScale, 0.5f, 4.0f);
    //RegisterRangedFloat("Landscape.UnderSeaTheshold", m_vertexCBCopy.m_underSeaThreshold, 0.5f, 4.0f);

    RegisterRangedFloat("Landscape.Sun.Distance", m_sunDistance, 0, 50.0f);
    RegisterRangedFloat("Landscape.Sun.HeightBodge (if 0, uses actual sun height)", m_sunHeightBodge, 0, 50.0f);
    RegisterRangedFloat("Landscape.Sun.Scale", m_sunScale, 0, 4.0f);
    RegisterRangedFloat("Landscape.Sun.Luminance", m_sunLuma, 0, 50);
}

Landscape::~Landscape()
{
    MaterialManager::Free(m_skyMaterial);
    MaterialManager::Free(m_sunMaterial);

    delete m_sun;
    delete m_sky;
    delete m_skyDepthStencilState;

    delete m_vertexConstantBuffer;

    delete m_sampler;

	Device::Get()->RemovePostProcess(m_waterPostProcess);
	delete m_waterPostProcess;

	delete m_terrain;
    delete m_water;

    TextureManager::Free(m_heightTexture);
    TextureManager::Free(m_roughnessTexture);
}

void Landscape::Update(const float dt, const DirectX::XMFLOAT3& globalLightVector)
{
    m_water->Update(dt);

    DirectX::XMFLOAT3 pos(globalLightVector);
    pos.x *= m_sunDistance;
    pos.y *= m_sunDistance;
    pos.z *= m_sunDistance;

    if (m_sunHeightBodge)
        pos.y = m_sunHeightBodge; // interim hack

    m_sunPosition = pos;
}

void Landscape::SetReflectionTexture(Texture* texture)
{
    m_water->SetReflectionTexture(texture);
}

void Landscape::SetReflectionCamera(Device* device, Camera* camera)
{
    DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(m_scale, m_heightScale, m_scale); // [DUPED] y is weird, surely this would be more useful as: m_scale * m_heightScale

    m_water->SetReflectionCamera(device, scaleMatrix, camera);
}

void Landscape::RenderCommon(Device* device) // this makes no sense any more, split it
{
    DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(m_scale, m_heightScale, m_scale); // [DUPED] y is weird, surely this would be more useful as: m_scale * m_heightScale
    device->SetPerObjectConstants(scaleMatrix);

    device->SetVertexShaderResource(0, m_heightTexture, m_sampler);     // water doesn't need this
    device->SetVertexShaderResource(1, m_roughnessTexture, m_sampler);  // terrain doesn't need this

    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_LandscapeShared, m_vertexConstantBuffer); // underSeaThreshold isn't used any more
}

void Landscape::RenderSky(Device* device)
{
    device->SetSunPosition(m_sunPosition, m_sunScale);

    device->PushDepthStencilState(m_skyDepthStencilState, 0);

    {
        ScopedDebugEvent marker(device, "Sky");

        float scale = m_scale * m_skyScale;

        #ifdef DEBUG_SKY
            scale = 10.0f;
            DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(scale, scale, scale);
        #else
            DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(scale, scale, scale);
            //matrix *= DirectX::XMMatrixRotationX((float)M_PI / 2.0f);
            matrix *= DirectX::XMMatrixTranslation(0, -m_scale * 0.5f, 0);
        #endif

        m_sky->Render(device, matrix);

    }

    {
        ScopedDebugEvent marker(device, "Sun");

        DirectX::XMMATRIX matrix = DirectX::XMMatrixScaling(m_sunScale, m_sunScale, m_sunScale);
        matrix *= DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3(&m_sunPosition));
        m_sun->Render(device, matrix);
    }

    device->PopDepthStencilState();
}

void Landscape::RenderTerrain(Device* device, bool seaClip)
{
    RenderCommon(device);

    if (seaClip)
    {
        // for an up vector, clip anything *below* sealevel
        DirectX::XMFLOAT4 clipPlane = DirectX::XMFLOAT4(0, 1, 0, -GetSeaLevel());

        m_terrain->Render(device, &clipPlane);
    }
    else
        m_terrain->Render(device);
}

void Landscape::RebuildConstantBuffers()
{
    Device* device = Device::Get();

    VertexCB* vcb = (VertexCB*)device->Map(m_vertexConstantBuffer);
    memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    device->Unmap(m_vertexConstantBuffer);

    m_sunMaterial->GetPixelConstantBufferCache()->m_matDiffuseColour = DirectX::XMFLOAT4(m_sunLuma, m_sunLuma, m_sunLuma, 1.0f);
    m_sunMaterial->UpdateConstantBufferDataFromCache();
}

void Landscape::RebuildAllShaders(Device* device)
{
    m_terrain->RebuildAllShaders(device);
    m_water->RebuildAllShaders(device);
}

float Landscape::GetSeaLevel() const
{
    return m_water->GetSeaLevel();
}