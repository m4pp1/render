#include "stdafx.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Camera/Camera.h"

// https://books.google.co.uk/books?id=KfrRBQAAQBAJ&pg=PA526&lpg=PA526&dq=calculate+scissor+rect+for+light&source=bl&ots=PPCNJNY2mc&sig=_bJBi7CEUFLl8RJitbVTOJRNRU0&hl=en&sa=X&ved=0ahUKEwjxhbzB0a_RAhVGcRQKHSqvBSgQ6AEIKTAC#v=onepage&q=calculate%20scissor%20rect%20for%20light&f=false
// aka https://searchcode.com/codesearch/view/10329912/
// however, http://gamedevs.org/uploads/deferred-shading-tutorial.pdf does look more promising
void CalcScissorRect(Camera* camera, const DirectX::XMFLOAT3& posVS, float radius, const ScissorRect& viewportRect, ScissorRect& scissorRect)
{
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    const DirectX::XMMATRIX& proj = (DirectX::XMMATRIX&)camera->GetProjMatrix();

    DirectX::XMFLOAT4 centreVS = DirectX::XMFLOAT4(posVS.x, posVS.y, posVS.z, 1.0f);

    // find extents of sphere
    DirectX::XMFLOAT4 lVS(centreVS);
    DirectX::XMFLOAT4 rVS(centreVS);
    DirectX::XMFLOAT4 tVS(centreVS);
    DirectX::XMFLOAT4 bVS(centreVS);

    lVS.x -= radius;
    rVS.x += radius;
    tVS.y += radius;
    bVS.y -= radius;

    // for each of these points, determine if the (unsigned) larger is on the near or far plane and choose appropriately.
    // (when we perspective project the shape (imagine for a cube) the screen space extents differ at the near and far planes.
    // eg. a 3d cube wholy on the left hand side of the screen will have a larger x on the right hand side at the far plane than at the near plane)
    lVS.z = (lVS.x < 0.0f) ? (lVS.z - radius) : (lVS.z + radius);
    rVS.z = (rVS.x < 0.0f) ? (rVS.z + radius) : (rVS.z - radius);
    tVS.z = (tVS.y < 0.0f) ? (tVS.z + radius) : (tVS.z - radius);
    bVS.z = (bVS.y < 0.0f) ? (bVS.z - radius) : (bVS.z + radius);

    // z clip plane clamp
    lVS.z = std::min(std::max(lVS.z, zNear), zFar);
    rVS.z = std::min(std::max(rVS.z, zNear), zFar);
    tVS.z = std::min(std::max(tVS.z, zNear), zFar);
    bVS.z = std::min(std::max(bVS.z, zNear), zFar);

    // convert to clipspace using (just the fov from) perspective transform
    float lCS = lVS.x * proj.r[0].m128_f32[0] / lVS.z;
    float rCS = rVS.x * proj.r[0].m128_f32[0] / rVS.z;
    float tCS = tVS.y * proj.r[1].m128_f32[1] / tVS.z;
    float bCS = bVS.y * proj.r[1].m128_f32[1] / bVS.z;

    // 2d clip space clamp
    lCS = std::min(std::max(lCS, -1.0f), 1.0f);
    rCS = std::min(std::max(rCS, -1.0f), 1.0f);
    tCS = std::min(std::max(tCS, -1.0f), 1.0f);
    bCS = std::min(std::max(bCS, -1.0f), 1.0f);

    // convert to screen coordinates (ie. 0..1)
    float lSS = lCS * 0.5f + 0.5f;
    float rSS = rCS * 0.5f + 0.5f;
    float tSS = tCS * 0.5f + 0.5f;
    float bSS = bCS * 0.5f + 0.5f;

    // flip Y
    tSS = 1.0f - tSS;
    bSS = 1.0f - bSS;

    // scale up to screen coordinates
    float w = (float)(viewportRect.right - viewportRect.left);
    float h = (float)(viewportRect.bottom - viewportRect.top);

    lSS *= w;
    rSS *= w;
    tSS *= h;
    bSS *= h;

    // finally, convert to integers and fill structure
    scissorRect.left = (LONG)lSS + viewportRect.left;
    scissorRect.right = (LONG)rSS + viewportRect.left;
    scissorRect.top = (LONG)tSS + viewportRect.top;
    scissorRect.bottom = (LONG)bSS + viewportRect.top;
}

void DeviceLight::Init(const Light& srcLight, Camera* camera, const ScissorRect& viewportRect, ScissorRect& scissorRect)
{
    const DirectX::XMMATRIX& viewMatrix = (const DirectX::XMMATRIX&)camera->GetViewMatrix();
    DirectX::XMMATRIX viewMatrixRotation(viewMatrix);
    viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

    if (srcLight.m_isPoint)
    {
        // transform position to view space
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&srcLight.m_vector);
        pos = DirectX::XMVector3TransformCoord(pos, viewMatrix);
        DirectX::XMStoreFloat3(&m_lightPosDir, pos);

        CalcScissorRect(camera, m_lightPosDir, srcLight.m_radius, viewportRect, scissorRect);

        m_lightInvRadiusSquare = 1.0f / (srcLight.m_radius * srcLight.m_radius);
    }
    else
    {
        DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&srcLight.m_vector);
        vec = DirectX::XMVector3Normalize(vec);

        if (srcLight.m_worldSpaceDirectional)
            vec = DirectX::XMVector3TransformCoord(vec, viewMatrixRotation);

        DirectX::XMStoreFloat3(&m_lightPosDir, vec);
    }

    m_lightColour = /*SRGBiseColour*/(srcLight.m_colour); // for rationale for removal, see SRGBiseColour() in Device_DX11.cpp
}
