#pragma once
#include "Material/Material.h"
#include "Scene/SceneRenderPass.h"
#include "Device.h"

/* LEGACY:
inline void Material::UpdateConstantBufferDataFromCache()
{
#ifdef VULKAN
	// VULKAN_TODO: fix this later
#else
    Device* device = Device::Get();

    assert(m_pixelConstantBufferCache.m_matSpecularColourShininess.w >= Device::s_specPowerRangeMin);
    assert(m_pixelConstantBufferCache.m_matSpecularColourShininess.w <= Device::s_specPowerRangeMax);

    {
        void* data = device->Map(m_vertexConstantBuffer);
        memcpy(data, &m_vertexConstantBufferCache, sizeof(m_vertexConstantBufferCache));
        device->Unmap(m_vertexConstantBuffer);
    }

    {
        void* data = device->Map(m_pixelConstantBuffer);
        memcpy(data, &m_pixelConstantBufferCache, sizeof(m_pixelConstantBufferCache));
        device->Unmap(m_pixelConstantBuffer);
    }
#endif
}*/

inline const SceneRenderPass Material::GetSceneRenderPass() const
{
/* LEGACY: although, we definitely want that, it just can't
    // force into transparent pass if blend state set to alpha
    if (m_blendState == Blend_Alpha)
        return SceneRenderPass_Transparent;

		return SceneRenderPass_Opaque;
*/
	return m_sceneRenderPass;
}

/* LEGACY: move to Device::Push/PopMaterial funcs
inline void Material::PreRender(Device* device)
{
    RasteriserOptions rop = ROP_Default;
    #ifdef MATERIAL_CREATE_DEBUG_ROP
    if (device->IsScenePassWireframe())
        rop = ROP_Debug;
    #endif

    device->PushBlendState(m_blendStates[m_blendState]);
    device->PushRasteriserState(m_rasteriserStates[rop][m_cullMode]);
    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PerObjectMaterial, m_vertexConstantBuffer);
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PerObjectMaterial, m_pixelConstantBuffer);
}

inline void Material::PostRender(Device* device)
{
    device->PopRasteriserState();
    device->PopBlendState();
}
*/