// Materials created through importers have a fairly fixed set expectations.
// ie. we know what texture slots we'll have and our uniform buffer requirements
// (maybe ImportedMaterial is a better name?)
#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class ConstantBuffer;

// for use in imported materials.
// material slots (hopefully) map directly to MaterialTextureSetup.m_uvSource.
enum GenericMaterialSlotID
{
    // TODO: add a Generic prefix to the enum?
    GenericMaterialSlotID_Diffuse0 = 0,
    GenericMaterialSlotID_Normal0,
    GenericMaterialSlotID_Specular0,
    GenericMaterialSlotID_Height0,
    GenericMaterialSlotID_Reflect0,
    GenericMaterialSlotID_DetailNormal0,
    GenericMaterialSlotID_DetailNormal1,
    GenericMaterialSlotID_DetailNormal2,
    GenericMaterialSlotID_Mask,

    num_GenericMaterialSlotID
};

const char* GetGenericMaterialSlotName(const GenericMaterialSlotID ID);

struct GenericMaterialTextureSetup : MaterialTextureSetup
{
    GenericMaterialTextureSetup(const GenericMaterialSlotID ID)
        : MaterialTextureSetup(GetGenericMaterialSlotName(ID))
    {
        m_materialSlotID = (unsigned int)ID; // slightly contentious but keeps TextureLoaded working
    }

    void SetMaterialSlotID(const GenericMaterialSlotID ID)
    {
        m_materialSlotID = ID;
        m_materialSlotName = GetGenericMaterialSlotName(ID);
    }

    // copy ctor to cope with lack of shared_ptr<> in MaterialTextureSetup
    GenericMaterialTextureSetup(const GenericMaterialTextureSetup& other)
        : MaterialTextureSetup(other)
    {
    }
};

// TODO: possibly move to Vert/Frag naming scheme?
struct GenericMaterialVertexConstantBufferData
{
    glm::vec2               m_oneOverHeightMapSize;
};

// see cbPerObjectMaterial in SimplePixel.hlsl
struct GenericMaterialPixelConstantBufferData
{
    void InitDefaults()
    {
        // DEFERRED_LIGHTING will need this initialised to something
        m_matSpecularColourShininess = glm::vec4(0, 0, 0, 1);
    }

    glm::vec4               m_matAmbientColour;
    glm::vec4               m_matDiffuseColour; // tbh, weird to have this in the pixel shader. this is just per the stolen original
    glm::vec4               m_matSpecularColourShininess; // .rgb = colour, .a = shininess
    float                   m_reflectivity;
    float                   m_detailPower;
    float                   m_detailRange;
    float                   m_pad;
    float                   m_detailTile0[2];
    float                   m_detailTile1[2];
    float                   m_detailTile2[2];
};

struct GenericMaterialSetup : MaterialSetup
{
    GenericMaterialVertexConstantBufferData m_genericVert;
    GenericMaterialPixelConstantBufferData  m_genericFrag;
    bool m_useMaskAsTransparency = false;

    GenericMaterialSetup()
    {
        m_genericFrag.InitDefaults();

        AddConstantBuffer(/*MaterialUniformSlot_Default*/"cbPerObjectMaterial", ShaderType_Vert, &m_genericVert, sizeof(m_genericVert));
        AddConstantBuffer(/*MaterialUniformSlot_Default*/"cbPerObjectMaterial", ShaderType_Frag, &m_genericFrag, sizeof(m_genericFrag));
    }

    const MaterialTextureSetup* GetTextureSlot(const ShaderType shaderType, const GenericMaterialSlotID slotID) const
    {
        return GetTexture(shaderType, GetGenericMaterialSlotName(slotID));
    }

    const bool HasMaterialSlot(const ShaderType shaderType, const GenericMaterialSlotID slotID) const
    {
        return GetTextureSlot(shaderType, slotID) != nullptr;
    }

    void TextureLoaded(const MaterialTextureSetup& texSetup);
};