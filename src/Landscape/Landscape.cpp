#include "stdafx.h"
#include "Landscape/Landscape.h"

#include "Landscape/Terrain.h"
#include "Landscape/Water.h"
#include "Texture/TextureManager.h"
#include "FileSystem.h"
#include "Device.h"

Landscape::Landscape(Device* device, const char* heightMap, const char* seaMask)
    : m_scale(20.0f)
    , m_heightScale(1.0f)
{
    m_heightTexture = TextureManager::Load(heightMap, false, true);
    m_roughnessTexture = TextureManager::Load(seaMask, false, true);

    m_terrain = new Terrain(device, m_heightTexture, m_roughnessTexture);
    m_water = new Water(device, m_heightTexture, m_roughnessTexture);

    RegisterRangedFloat("Landscape.XZScale", m_scale, 0.5f, 50.0f);
    RegisterRangedFloat("Landscape.YScale", m_heightScale, 0.5f, 4.0f);
}

Landscape::~Landscape()
{
    delete m_terrain;
    delete m_water;

    TextureManager::Free(m_heightTexture);
    TextureManager::Free(m_roughnessTexture);
}

void Landscape::Update(const float dt)
{
    m_water->Update(dt);
}

void Landscape::RenderTerrain(Device* device)
{
    DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(m_scale, m_heightScale, m_scale);
    device->SetPerObjectConstants(scaleMatrix);

    m_terrain->Render(device);
}

void Landscape::RenderWater(Device* device)
{
    DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(m_scale, m_heightScale, m_scale);
    device->SetPerObjectConstants(scaleMatrix);

    m_water->Render(device);
}

void Landscape::TweakEventRaised(int id)
{
}

void Landscape::RebuildAllShaders(Device* device)
{
    m_terrain->RebuildAllShaders(device);
    m_water->RebuildAllShaders(device);
}
