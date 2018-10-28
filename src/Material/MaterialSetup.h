#pragma once
#include "stdafx.h"
#include "Texture/TextureSetup.h"
#include "Texture/TextureSampler.h"
#include "State/RasteriserState.h"
#include "Scene/SceneRenderPass.h" // or just use an int?

struct MaterialTextureSetup : TextureSetup
{
    MaterialTextureSetup() 
        : m_uvSource(0)
    {
    }

    TextureSamplerSetup     m_sampler;
    unsigned int            m_uvSource; // ie. 0=TEXCOORD0 etc (likely this is the binding index in Vulkan)
};

// bare minimum to setup a Material, we should use this wherever we wish to set Texture(s).
// actual uniform data will be written in later (? - potentially we could pass the buffer in here)
// no state belongs here, only textures and uniform data.
struct MaterialSetup
{
    MaterialSetup()
        : m_numVertUniformBytes(0)
		, m_numFragUniformBytes(0)
		, m_sceneRenderPass(SceneRenderPass_Opaque)
		/*m_cullMode(CullMode_Back)				// MAT_TODO: figure out how to handle this
        ,   m_forceTransparent(false)*/
    {
    }

    std::string                 m_name;
	SceneRenderPass				m_sceneRenderPass;	// i think we need something like this for sorting
    /*CullMode                    m_cullMode;
    bool                        m_forceTransparent;*/

	void SetTexture(unsigned int materialSlotId, const MaterialTextureSetup& textureSetup)
	{
		assert(textureSetup.m_uvSource == materialSlotId); // tbd
		for (std::vector<MaterialTextureSetup>::iterator iter = m_fragTextures.begin(); iter != m_fragTextures.end(); ++iter)
		{
			if (iter->m_uvSource == materialSlotId)
			{
				*iter = textureSetup;
				return;
			}
		}
		m_fragTextures.push_back(textureSetup);
	}

	void SetVertUniformBytes(void* pBytes, size_t numBytes)
	{
		m_vertUniformBytes = pBytes;
		m_numVertUniformBytes = numBytes;
	}
	
	void SetFragUniformBytes(void* pBytes, size_t numBytes)
	{
		m_fragUniformBytes = pBytes;
		m_numFragUniformBytes = numBytes;
	}

	// TODO: possibly we hide some of this data
	void*								m_vertUniformBytes;
	size_t 								m_numVertUniformBytes;

	void*								m_fragUniformBytes;
	size_t								m_numFragUniformBytes;

	std::vector<MaterialTextureSetup>	m_vertTextures;	// m_uvSource still makes sense in this context
	std::vector<MaterialTextureSetup>	m_fragTextures;
};