#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Camera/Camera.h"
#include "Maths/Bounds.h"

class Frustum
{
public:
    Frustum(const Camera& camera);

    // returns true if partially or completely inside
    bool Test(const DirectX::XMVECTOR& point) const;
    bool Test(const DirectX::XMVECTOR& point, const float radius) const;
    bool Test(const Bounds& bounds) const;

private:
    enum Planes
    {
        Left,
        Right,
        Top,
        Bottom,
        Near,
        Far,

        Num_Planes
    };

    DirectX::XMVECTOR m_planes[Num_Planes];
};