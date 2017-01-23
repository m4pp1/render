#include "stdafx.h"
#include "Light/Light.h"
#include "Camera.h"

DirectX::XMMATRIX Light::GetWorldMatrix(Camera* camera) const
{
    DirectX::XMMATRIX worldMatrix;

    if (m_isPoint)
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&m_vector);
        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);
    }
    else
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&m_vector);
        pos = DirectX::XMVector3Normalize(pos);

        float scale = 30.0f;
        DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
        pos = DirectX::XMVector3TransformCoord(pos, scaleMatrix);

        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);

        // if it's a view space light
        if (m_worldSpaceDirectional == false)
        {
            // should probably consider making a getViewRotationMatrix available (and stored to avoid work)
            DirectX::XMMATRIX viewMatrixRotation = camera->GetViewMatrix();
            viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

            DirectX::XMMATRIX invViewMatrixRotation = DirectX::XMMatrixInverse(NULL, viewMatrixRotation);
            worldMatrix *= invViewMatrixRotation;
        }
    }

    return worldMatrix;
}
