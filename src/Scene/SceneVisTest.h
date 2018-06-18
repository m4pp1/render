// just something to abstract away passing Frustum directly to SceneObject::RenderRecursive()
// so we can beef up tests with octree etc later
// tbh, possibly this should be part of View instead
#pragma once
#include "Camera/Frustum.h"

class SceneVisTest
{
public:
    SceneVisTest(const Frustum& frustum)
        : m_frustum(frustum)
    {
    }

    bool IsVisible(const Bounds& worldBounds) const
    {
        return m_frustum.Test(worldBounds);
    }

    bool IsVisible(const DirectX::XMVECTOR& point, float radius) const
    {
        return m_frustum.Test(point, radius);
    }

private:
    Frustum m_frustum;
};
