#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Maths/Bounds.h"

class Frustum
{
public:
    Frustum(const Camera& camera);

    // returns true if partially or completely inside
    bool Test(const glm::vec3& point) const;
    bool Test(const glm::vec3& point, const float radius) const;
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

    glm::vec4 m_planes[Num_Planes];
};