/*
 * several refs here as my maths is awful
 * - plane extraction: 
 *   - https://stackoverflow.com/questions/12836967/extracting-view-frustum-planes-hartmann-gribbs-method
 *     which links to https://fgiesen.wordpress.com/2012/08/31/frustum-planes-from-the-projection-matrix/
 *     and http://www8.cs.umu.se/kurser/5DV051/HT12/lab/plane_extraction.pdf
 *   - rastertek fudges the matrix using 'SCREEN_DEPTH' here, which seems to be the far plane anyway?!
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp 
 *   - this looks like a more modern equivalent 
 *     https://github.com/turanszkij/WickedEngine/blob/master/WickedEngine/wiFrustum.cpp
 *   > ended up most happy with this though, which is more in line with what i was expecting, and uses (modern) DirectX types  
 *     BoundingFrustum::BoundingFrustum(CXMMATRIX transform)
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp
 *
 * - intersection tests
 *   - legacy D3DX version
 *     http://www.rastertek.com/dx10tut16.html 
 *   - more up to date version
 *     this uses XMVectorGetX(XMPlaneDotCoord()) for the test, so gets a boolean response
 *     https://github.com/turanszkij/WickedEngine/blob/master/WickedEngine/wiFrustum.cpp has a 
 *   - this uses SIMD throughout, which is cute, but has no early out and is IMO less readable
 *     inline ContainmentType XM_CALLCONV BoundingFrustum::Contains( FXMVECTOR Point ) const
 *     https://github.com/Microsoft/DirectXMath/blob/master/Inc/DirectXCollision.inl
 *   > BoundingFrustum::Encloses() tests here
 *     again, this works for me, and has nice early outs
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp
 *     note this also uses
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.hpp
 */

#include "stdafx.h"
#include "RenderAPI/Core/Camera/Frustum.h"

Frustum::Frustum(const Camera& camera)
{
    const DirectX::XMMATRIX& view = camera.GetViewMatrix();
    const DirectX::XMMATRIX& proj = camera.GetPerspectiveMatrix();
    DirectX::XMMATRIX viewProj = DirectX::XMMatrixMultiply(view, proj);

    viewProj = DirectX::XMMatrixTranspose(viewProj);

    m_planes[Left] = DirectX::XMVectorAdd(viewProj.r[3], viewProj.r[0]);
    m_planes[Right] = DirectX::XMVectorSubtract(viewProj.r[3], viewProj.r[0]);

    m_planes[Top] = DirectX::XMVectorSubtract(viewProj.r[3], viewProj.r[1]);
    m_planes[Bottom] = DirectX::XMVectorAdd(viewProj.r[3], viewProj.r[1]);

    m_planes[Near] = viewProj.r[2];
    m_planes[Far] = DirectX::XMVectorSubtract(viewProj.r[3], viewProj.r[2]);

    for (int i = 0; i < Num_Planes; ++i)
        m_planes[i] = DirectX::XMPlaneNormalize(m_planes[i]);
}

bool Frustum::Test(const DirectX::XMVECTOR& point) const
{
    for (int i = 0; i < Num_Planes; ++i)
    {
        DirectX::XMVECTOR dot = DirectX::XMPlaneDotCoord(m_planes[i], point);
        if (DirectX::XMVectorGetX(dot) < 0.0f)
            return false;
    }

    return true;
}

bool Frustum::Test(const DirectX::XMVECTOR& point, const float radius) const
{
    for (int i = 0; i < Num_Planes; ++i)
    {
        DirectX::XMVECTOR dot = DirectX::XMPlaneDotCoord(m_planes[i], point);
        if (DirectX::XMVectorGetX(dot) < -radius)
            return false;
    }

    return true;
}

bool Frustum::Test(const Bounds& bounds) const
{
    for (int i = 0; i < Num_Planes; ++i)
    {
        // MaxPointAlongNormal is 'intersects'. use Min instead for 'entirely contains'
        DirectX::XMVECTOR p = bounds.MaxPointAlongNormal(m_planes[i]); 
        DirectX::XMVECTOR dot = DirectX::XMPlaneDotCoord(m_planes[i], p);
        if (DirectX::XMVectorGetX(dot) < 0.0f)
            return false;
    }

    return true;
}