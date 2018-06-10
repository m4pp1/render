#pragma once
#include "Material/Material.h"
#include "Device.h"

inline void Material::UpdateConstantBufferDataFromCache()
{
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
}

inline void Material::PreRender(Device* device)
{
    RasteriserOptions rop = ROP_Default;
    #ifdef MATERIAL_CREATE_DEBUG_ROP
    if (device->IsScenePassWireframe())
        rop = ROP_Debug;
    #endif

    device->PushRasteriserState(m_rasteriserState[rop][m_cullMode]);
    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PerObjectMaterial, m_vertexConstantBuffer);
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PerObjectMaterial, m_pixelConstantBuffer);
}

inline void Material::PostRender(Device* device)
{
    device->PopRasteriserState();
}
