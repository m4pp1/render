#include "stdafx.h"
#include "SceneObject/FadeCullSceneObject.h"
#include "Device.h"
#include "Camera/Camera.h"
#include "Buffer/ConstantBuffer.h"
#include "DebugUtil/Log.h"

#undef min
#undef max
#include <limits>

FadeCullSceneObject::FadeCullSceneObject(float fadeDist, float cullDist)
    : m_fadeDist(fadeDist)
    , m_cullDist(cullDist)
{
    // filthy hackery so our Render() is called
    // even though we don't have any bounding
    float min = std::numeric_limits<float>::lowest();
    float max = std::numeric_limits<float>::max();

    m_bounds.Set(
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(min, min, min)),
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(max, max, max)));

    //
    m_vertexConstantBuffer = Device::Get()->CreateConstantBuffer(ResourceName("FadeCullVCB"), NULL, sizeof(cbPerObjectUserVertexConstantBuffer), true);
    m_pixelConstantBuffer  = Device::Get()->CreateConstantBuffer(ResourceName("FadeCullPCB"), NULL, sizeof(cbPerObjectUserPixelConstantBuffer),  true);
}

FadeCullSceneObject::~FadeCullSceneObject()
{
    delete m_vertexConstantBuffer;
    delete m_pixelConstantBuffer;
}

bool FadeCullSceneObject::Render(Device* device, const DirectX::XMMATRIX& worldMatrix, const int sceneRenderPass)
{
    Camera* camera = device->GetCamera();
    const DirectX::XMMATRIX& cameraView = camera->GetViewMatrix();
    DirectX::XMMATRIX modelView = worldMatrix * cameraView;
    float z = DirectX::XMVectorGetZ(modelView.r[3]);

    if (z > m_cullDist)
        return false;

    cbPerObjectUserVertexConstantBuffer* vcb = (cbPerObjectUserVertexConstantBuffer*)device->Map(m_vertexConstantBuffer);
    device->Unmap(m_vertexConstantBuffer);

    cbPerObjectUserPixelConstantBuffer* pcb = (cbPerObjectUserPixelConstantBuffer*)device->Map(m_pixelConstantBuffer);
    float fade = (z < m_fadeDist) ? 1.0f : (1.0f - ((z - m_fadeDist) / (m_cullDist - m_fadeDist)));
    pcb->g_fade = fade;
    device->Unmap(m_pixelConstantBuffer);

    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_User, m_vertexConstantBuffer);
    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_User, m_pixelConstantBuffer);

    Log("z: %.02f fade: %.02f\n", z, fade);

    return true;
}