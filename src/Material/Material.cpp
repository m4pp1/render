#include "stdafx.h"
#include "Material/Material.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"
#include "Device.h"
#include "Contrib/AssImp/include/material.h"

Material::Material(const std::string& name, aiMaterial* data)
    :   m_name(name)
    ,   m_refCount(1)
    ,   m_diffuseTexture(NULL)
{
    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_DIFFUSE); ++t)
    {
        aiString path;
        aiTextureMapping mapping;
        unsigned int texCoordIndex;
        float blend;
        union { aiTextureOp op; UINT64 fudge; } textureOp; // these enums aren't properly padded to 64bit. without this, we corrupt the stack
        union { aiTextureMapMode mode; UINT64 fudge; } mapMode;
        aiReturn result = data->GetTexture(aiTextureType_DIFFUSE, t, &path, &mapping, &texCoordIndex, &blend, &textureOp.op, &mapMode.mode);
        assert(result == aiReturn_SUCCESS);
        assert(mapping == aiTextureMapping_UV);
        assert(texCoordIndex == 0);

        m_diffuseTexture = TextureManager::Load(path.C_Str());

        D3D11_SAMPLER_DESC samplerDesc = {};
        samplerDesc.Filter = D3D11_FILTER_MINIMUM_MIN_MAG_MIP_LINEAR; // good?

        D3D11_TEXTURE_ADDRESS_MODE dxAddressing = (D3D11_TEXTURE_ADDRESS_MODE)0;
        switch (mapMode.mode)
        {
        case aiTextureMapMode_Wrap:     dxAddressing = D3D11_TEXTURE_ADDRESS_WRAP;      break;
        case aiTextureMapMode_Clamp:    dxAddressing = D3D11_TEXTURE_ADDRESS_CLAMP;     break;
        case aiTextureMapMode_Mirror:   dxAddressing = D3D11_TEXTURE_ADDRESS_MIRROR;    break;
        default:                        assert(0);                                      break;
        }
        samplerDesc.AddressU = dxAddressing;
        samplerDesc.AddressV = dxAddressing;
        samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDesc.MipLODBias = 0;
        samplerDesc.MaxAnisotropy = 1;
        samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
        samplerDesc.MinLOD = 0;
        samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
        m_diffuseState = Device::Get()->CreateSamplerState(samplerDesc);
    }
}

Material::~Material()
{
    if (m_diffuseTexture)
        TextureManager::Free(m_diffuseTexture);

    m_diffuseState->Release();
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
