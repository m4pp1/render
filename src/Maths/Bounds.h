#pragma once
#include "stdafx.h"

class Bounds
{
public:
    // default copy ctor is fine

    Bounds()
        : m_init(false)
    {

    }

    bool IsInitialised() const { return m_init; }

    void Set(const DirectX::XMVECTOR bmin, const DirectX::XMVECTOR bmax)
    {
        m_init = true;
        m_min = bmin;
        m_max = bmax;
    }

    const DirectX::XMVECTOR GetMin() const { return m_min; }
    const DirectX::XMVECTOR GetMax() const { return m_max; }

    void Union(const DirectX::XMVECTOR other)
    {
        if (m_init == false)
        {
            m_min = other;
            m_max = other;
        }
        else
        {
            m_min = DirectX::XMVectorMin(m_min, other);
            m_max = DirectX::XMVectorMax(m_max, other);
        }

        m_init = true;
    }

    void Union(const Bounds& other)
    {
        if (other.m_init)
        {
            if (m_init)
            {
                m_min = DirectX::XMVectorMin(m_min, other.m_min);
                m_max = DirectX::XMVectorMax(m_max, other.m_max);
            }
            else
            {
                m_min = other.m_min;
                m_max = other.m_max;
            }
            m_init = true;
        }
    }

    Bounds Transform(const DirectX::XMMATRIX& matrix) const
    {
        Bounds ret;

        if (m_init)
        {
            ret.m_init = true;
            // previously used XMVector4Transform() but that relies on .w != 0

            #if 0
            ret.m_min = DirectX::XMVector3TransformCoord(m_min, matrix);
            ret.m_max = DirectX::XMVector3TransformCoord(m_max, matrix);
            #else // our matrix has a -y scale
            DirectX::XMVECTOR v1 = DirectX::XMVector3TransformCoord(m_min, matrix);
            DirectX::XMVECTOR v2 = DirectX::XMVector3TransformCoord(m_max, matrix);

            ret.m_min = DirectX::XMVectorMin(v1, v2);
            ret.m_max = DirectX::XMVectorMax(v1, v2);
            #endif
        }

        return ret;
    }

    DirectX::XMVECTOR CalcCentre() const
    {
        DirectX::XMVECTOR centre = DirectX::XMVectorMultiplyAdd(
            DirectX::XMVectorSubtract(m_max, m_min),
            DirectX::g_XMOneHalf,
            m_min);
        return centre;
    }

    float CalcRadius() const
    {
        float radius;

        if (m_init)
        {
            #if 1 // bounding may not be around centre
            DirectX::XMVECTOR vCentre = CalcCentre();
            DirectX::XMVECTOR vMin = DirectX::XMVectorSubtract(m_min, vCentre);
            DirectX::XMVECTOR vMax = DirectX::XMVectorSubtract(m_min, vCentre);
            #endif

            radius =          fabsf(DirectX::XMVectorGetX(vMin));
            radius = std::max(fabsf(DirectX::XMVectorGetY(vMin)), radius);
            radius = std::max(fabsf(DirectX::XMVectorGetZ(vMin)), radius);

            radius =          fabsf(DirectX::XMVectorGetX(vMax));
            radius = std::max(fabsf(DirectX::XMVectorGetY(vMax)), radius);
            radius = std::max(fabsf(DirectX::XMVectorGetZ(vMax)), radius);
        }
        else
        {
            radius = 0.0f;
        }

        return radius;
    }

    // taken from https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp
    // for use in Frustum tests
    DirectX::XMVECTOR MinPointAlongNormal(DirectX::XMVECTOR n) const
    {
        const DirectX::XMVECTOR control = DirectX::XMVectorGreaterOrEqual(n, DirectX::XMVectorZero());
        return DirectX::XMVectorSelect(m_max, m_min, control);
    }

    DirectX::XMVECTOR MaxPointAlongNormal(DirectX::XMVECTOR n) const
    {
        const DirectX::XMVECTOR control = DirectX::XMVectorGreaterOrEqual(n, DirectX::XMVectorZero());
        return DirectX::XMVectorSelect(m_min, m_max, control);
    }

private:
    DirectX::XMVECTOR m_min;
    DirectX::XMVECTOR m_max;
    bool m_init;
};