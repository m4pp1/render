// clipping from FragmentFactory.cpp in https://software.intel.com/en-us/articles/forward-clustered-shading
// which seems to be based on http://efficientshading.com/2012/01/01/clustered-deferred-and-forward-shading/
// minor tweaks for move to directx vector types
#pragma once
#include "stdafx.h"
#include <algorithm>
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/Light.h"
#include "Maths/MiscGLM.h"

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
inline glm::vec4 ComputeClipRegion(
    const glm::vec3& lightPosView, float lightRadius,
    const glm::matrix& cameraProj, const glm::vec4& cameraNearFar)
{
    // Early out with empty rectangle if the light is too far behind the view frustum
    glm::vec4 clipRegion(1, 1, 0, 0);

    if (lightPosView.z + lightRadius >= cameraNearFar.x)
    {
        glm::vec2 clipMin = glm::vec2(-1.0f, -1.0f);
        glm::vec2 clipMax = glm::vec2( 1.0f,  1.0f);

        UpdateClipRegion( lightPosView.x, lightPosView.z, lightRadius, cameraProj[0].x, clipMin.x, clipMax.x);
        UpdateClipRegion(-lightPosView.y, lightPosView.z, lightRadius, cameraProj[1].y, clipMin.y, clipMax.y);

        clipRegion = glm::float4(clipMin.x, clipMin.y, clipMax.x, clipMax.y);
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

    glm::vec3 lightView = glm::transform(light.m_vector, camera->GetViewMatrix());

    glm::vec4 cameraNearFar = glm::vec4(camera->GetZNear(), camera->GetZFar(), 0.0f, 0.0f); // confusingly: far,near passed in original code
    const glm::matrix& cameraProj = camera->GetProjMatrix();

    // compute view space quad
    glm::vec4 clipRegion = ComputeClipRegion(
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
