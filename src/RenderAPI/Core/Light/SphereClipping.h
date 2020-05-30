// clipping from FragmentFactory.cpp in https://software.intel.com/en-us/articles/forward-clustered-shading
// which seems to be based on http://efficientshading.com/2012/01/01/clustered-deferred-and-forward-shading/
// minor tweaks for move to directx vector types
#pragma once
#include "stdafx.h"
#include <algorithm>
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/Light.h"

template<typename T>
T clamp(T v, T lb, T ub)
{
    return std::min(std::max(v, lb), ub);
}

inline void UpdateClipRegionRoot(
    float nc,          // Tangent plane x/y normal coordinate (view space)
    float lc,          // Light x/y coordinate (view space)
    float lz,          // Light z coordinate (view space)
    float lightRadius,
    float cameraScale, // Project scale for coordinate (_11 or _22 for x/y respectively)
    float& clipMin,
    float& clipMax)
{
    float nz = (lightRadius - nc * lc) / lz;
    float pz = (lc * lc + lz * lz - lightRadius * lightRadius) / (lz - (nz / nc) * lc);

    if (pz > 0.0f)
    {
        float c = -nz * cameraScale / nc;
        if (nc > 0.0f)
        {
            // Left side boundary
            clipMin = std::max(clipMin, c);
        }
        else
        {
            // Right side boundary
            clipMax = std::min(clipMax, c);
        }
    }
}

inline void UpdateClipRegion(
    float lc,          // Light x/y coordinate (view space)
    float lz,          // Light z coordinate (view space)
    float lightRadius,
    float cameraScale, // Project scale for coordinate (_11 or _22 for x/y respectively)
    float& clipMin,
    float& clipMax)
{
    float rSq = lightRadius * lightRadius;
    float lcSqPluslzSq = lc * lc + lz * lz;
    float d = rSq * lc * lc - lcSqPluslzSq * (rSq - lz * lz);

    if (d > 0)
    {
        float a = lightRadius * lc;
        float b = sqrtf(d);
        float nx0 = (a + b) / lcSqPluslzSq;
        float nx1 = (a - b) / lcSqPluslzSq;

        UpdateClipRegionRoot(nx0, lc, lz, lightRadius, cameraScale, clipMin, clipMax);
        UpdateClipRegionRoot(nx1, lc, lz, lightRadius, cameraScale, clipMin, clipMax);
    }
}

// Returns bounding box [min.xy, max.xy] in clip [-1, 1] space.
inline DirectX::XMFLOAT4 ComputeClipRegion(
    const DirectX::XMFLOAT3& lightPosView, float lightRadius,
    const DirectX::XMMATRIX& cameraProj, const DirectX::XMFLOAT4& cameraNearFar)
{
    // Early out with empty rectangle if the light is too far behind the view frustum
    DirectX::XMFLOAT4 clipRegion = DirectX::XMFLOAT4(1, 1, 0, 0);

    if (lightPosView.z + lightRadius >= cameraNearFar.x)
    {
        DirectX::XMFLOAT2 clipMin = DirectX::XMFLOAT2(-1.0f, -1.0f);
        DirectX::XMFLOAT2 clipMax = DirectX::XMFLOAT2( 1.0f,  1.0f);

        UpdateClipRegion( lightPosView.x, lightPosView.z, lightRadius, cameraProj.r[0].m128_f32[0], clipMin.x, clipMax.x);
        UpdateClipRegion(-lightPosView.y, lightPosView.z, lightRadius, cameraProj.r[1].m128_f32[1], clipMin.y, clipMax.y);

        clipRegion = DirectX::XMFLOAT4(clipMin.x, clipMin.y, clipMax.x, clipMax.y);
    }

    return clipRegion;
}

// remember to use <= maxx
struct TileLightBounds
{
    int minx, miny, minz;
    int maxx, maxy, maxz;
};

inline void CalculateTileLightBounds(
    const int tilesX, const int tilesY, const int tilesZ,
    const Camera* camera, 
    const Light& light,
    TileLightBounds& lightBounds)
{
    if (light.m_isPoint == false)
    {
        lightBounds.minx = 0;
        lightBounds.maxx = tilesX - 1;
        lightBounds.miny = 0;
        lightBounds.maxy = tilesY - 1;
        lightBounds.minz = 0;
        lightBounds.maxz = tilesZ - 1;

        return;
    }

    DirectX::XMFLOAT3 lightView;
    DirectX::XMStoreFloat3(&lightView, DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&light.m_vector), (DirectX::XMMATRIX&)camera->GetViewMatrix()));

    DirectX::XMFLOAT4 cameraNearFar = DirectX::XMFLOAT4(camera->GetZNear(), camera->GetZFar(), 0.0f, 0.0f); // confusingly: far,near passed in original code
    const DirectX::XMMATRIX& cameraProj = (DirectX::XMMATRIX&)camera->GetProjMatrix();

    // compute view space quad
    DirectX::XMFLOAT4 clipRegion = ComputeClipRegion(
        lightView,
        light.m_radius,
        cameraProj, 
        cameraNearFar);

    // map coordinates to [0..1]
    clipRegion.x = (clipRegion.x + 1.0f) / 2.0f;
    clipRegion.y = (clipRegion.y + 1.0f) / 2.0f;
    clipRegion.z = (clipRegion.z + 1.0f) / 2.0f;
    clipRegion.w = (clipRegion.w + 1.0f) / 2.0f;

    // convert to tile space
    lightBounds.minx = (int)(clipRegion.x * tilesX);
    lightBounds.miny = (int)(clipRegion.y * tilesY);
    lightBounds.maxx = (int)(clipRegion.z * tilesX);
    lightBounds.maxy = (int)(clipRegion.w * tilesY);

    if (lightBounds.minx < 0) lightBounds.minx = 0;
    if (lightBounds.miny < 0) lightBounds.miny = 0;
    if (lightBounds.maxx >= tilesX) lightBounds.maxx = tilesX - 1;
    if (lightBounds.maxy >= tilesY) lightBounds.maxy = tilesY - 1;

    // calculate z range
    float center_z = (lightView.z - cameraNearFar.x) / (cameraNearFar.y - cameraNearFar.x);
    float dist_z = light.m_radius / (cameraNearFar.y - cameraNearFar.x);

    lightBounds.minz = (int)((center_z - dist_z) * tilesZ);
    lightBounds.maxz = (int)((center_z + dist_z) * tilesZ);

    if (lightBounds.minz < 0) lightBounds.minz = 0;
    if (lightBounds.maxz >= tilesZ) lightBounds.maxz = tilesZ - 1;
}
