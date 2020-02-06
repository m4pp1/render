#include "stdafx.h"
#include "Renderer/Scene/Resources/ResourceParams.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"

bool ResourceParams::Matches(const ResourceParams& other) const
{
    return
        m_loadFlags == other.m_loadFlags &&
        m_vertexShaderDefines == other.m_vertexShaderDefines &&
        m_pixelShaderDefines == other.m_pixelShaderDefines;
}

void ResourceParams::ApplyToShaderCodeSetup(ShaderCodeSetup& vertex, ShaderCodeSetup& pixel) const
{
    for (ShaderDefineVector::const_iterator iter = m_vertexShaderDefines.begin(); iter != m_vertexShaderDefines.end(); ++iter)
        vertex.AddDefine(iter->name.c_str(), iter->value.c_str());

    for (ShaderDefineVector::const_iterator iter = m_pixelShaderDefines.begin(); iter != m_pixelShaderDefines.end(); ++iter)
        pixel.AddDefine(iter->name.c_str(), iter->value.c_str());

    if (m_loadFlags & ResourceParams::LoadFlags_ForceTransparent)
        pixel.AddDefine("PREVENT_DEFERRED_LIGHTING", "");
}

void ResourceParams::ApplyToDefinesVector(ShaderDefineVector& vert, ShaderDefineVector& frag) const
{
    for (ShaderDefineVector::const_iterator iter = m_vertexShaderDefines.begin(); iter != m_vertexShaderDefines.end(); ++iter)
        vert.push_back(ShaderDefine(iter->name.c_str(), iter->value.c_str()));

    for (ShaderDefineVector::const_iterator iter = m_pixelShaderDefines.begin(); iter != m_pixelShaderDefines.end(); ++iter)
        frag.push_back(ShaderDefine(iter->name.c_str(), iter->value.c_str()));

    if (m_loadFlags & ResourceParams::LoadFlags_ForceTransparent)
        frag.push_back(ShaderDefine("PREVENT_DEFERRED_LIGHTING", ""));
}

void ResourceParams::ApplyToMaterialSetup(MaterialSetup& materialSetup) const
{
	if (m_loadFlags & ResourceParams::LoadFlags_ForceTransparent)
	{
		// TODO: needs more thought?
		/*materialSetup.m_forceTransparent = true;*/ // << see "this is quite strange" remark in AssImpMeshLoader
		materialSetup.m_sceneRenderPass = SceneRenderPass_Transparent;
	}
}
