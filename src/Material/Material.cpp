#include "stdafx.h"
#include "Material/Material.h"
#include "Material/MaterialSetup.h"
#include "Texture/Texture.h"
#include "Texture/TextureSampler.h"
#include "State/RasteriserState.h"
#include "Buffer/ConstantBuffer.h"
#include "Device.h"

Material::Material(const MaterialSetup& setup)
    :   m_name(setup.m_name)
    ,   m_refCount(1)
{
    Device* device = Device::Get();

    std::string vbName(setup.m_name);
    vbName.append("VB");
    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName(vbName), NULL, sizeof(VertexConstantBufferData), true);

    std::string pbName(setup.m_name);
    pbName.append("PB");
    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName(pbName), NULL, sizeof(PixelConstantBufferData), true);

    RasteriserStateSetup rasteriserStateSetup;
    rasteriserStateSetup.m_cullMode = setup.m_isTwoSided ? CullMode_None : CullMode_Back;
    m_rasteriserState = device->CreateRasteriserState(ResourceName(setup.m_name), rasteriserStateSetup);
}

Material::~Material()
{
    delete m_vertexConstantBuffer;
    delete m_pixelConstantBuffer;
    delete m_rasteriserState;
}

void Material::SetMaterialSlotData(const MaterialSlotID slotID, const TextureSetup& textureSetup)
{
    assert(slotID < num_MaterialSlotID);

    MaterialSlotData* slotData = &m_materialSlotData[slotID];
    slotData->Init(textureSetup);

    switch (slotID)
    {
    case MaterialSlotID_Diffuse0:
    case MaterialSlotID_Normal0:
    case MaterialSlotID_Specular0:
        // no extra setup necessary
        break;

    case MaterialSlotID_Height0:
        {
            VertexConstantBufferData* vertexData = GetVertexConstantBufferCache();

            DirectX::XMFLOAT4 heightData;
            heightData.x = 1.0f / slotData->m_texture->GetWidth();
            heightData.y = 1.0f / slotData->m_texture->GetHeight();
            vertexData->m_oneOverHeightMapSize = DirectX::XMLoadFloat4(&heightData);
        }
        break;

    case MaterialSlotID_Reflect0:
        assert(textureSetup.m_isCubeMap);
        break;

    default:
        assert(0);
        break;
    }
}

void Material::AddRef()
{
    ++m_refCount;
}

ULONG Material::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
