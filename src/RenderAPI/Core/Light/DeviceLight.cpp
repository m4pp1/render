#include "stdafx.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Maths/MiscGLM.h"

// https://books.google.co.uk/books?id=KfrRBQAAQBAJ&pg=PA526&lpg=PA526&dq=calculate+scissor+rect+for+light&source=bl&ots=PPCNJNY2mc&sig=_bJBi7CEUFLl8RJitbVTOJRNRU0&hl=en&sa=X&ved=0ahUKEwjxhbzB0a_RAhVGcRQKHSqvBSgQ6AEIKTAC#v=onepage&q=calculate%20scissor%20rect%20for%20light&f=false
// aka https://searchcode.com/codesearch/view/10329912/
// however, http://gamedevs.org/uploads/deferred-shading-tutorial.pdf does look more promising
void CalcScissorRect(Camera* camera, const glm::vec3& posVS, float radius, const ScissorRect& viewportRect, ScissorRect& scissorRect)
{
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    const glm::matrix& proj = camera->GetProjMatrix();

    glm::vec4 centreVS = glm::vec4(posVS.x, posVS.y, posVS.z, 1.0f);

    // find extents of sphere
    glm::vec4 lVS(centreVS);
    glm::vec4 rVS(centreVS);
    glm::vec4 tVS(centreVS);
    glm::vec4 bVS(centreVS);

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
    float lCS = lVS.x * proj[0].x / lVS.z;
    float rCS = rVS.x * proj[0].x / rVS.z;
    float tCS = tVS.y * proj[1].y / tVS.z;
    float bCS = bVS.y * proj[1].y / bVS.z;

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
    const glm::matrix& viewMatrix = camera->GetViewMatrix();
    glm::matrix viewMatrixRotation(viewMatrix);
    viewMatrixRotation[3] = glm::zero<glm::vec4>(); // clear out the translation

    if (srcLight.m_isPoint)
    {
        // transform position to view space
        m_lightPosDir = glm::transform(srcLight.m_vector, viewMatrix);

        CalcScissorRect(camera, m_lightPosDir, srcLight.m_radius, viewportRect, scissorRect);

        m_lightInvRadiusSquare = 1.0f / (srcLight.m_radius * srcLight.m_radius);
    }
    else
    {
        glm::vec3 vec = glm::normalize(srcLight.m_vector);

        if (srcLight.m_worldSpaceDirectional)
            vec = glm::transform(vec, viewMatrixRotation);

        m_lightPosDir = vec;
    }

    m_lightColour = /*SRGBiseColour*/(srcLight.m_colour); // for rationale for removal, see SRGBiseColour() in Device_DX11.cpp
}
