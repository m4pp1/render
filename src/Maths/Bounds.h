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
            ret.m_min = DirectX::XMVector4Transform(m_min, matrix);
            ret.m_max = DirectX::XMVector4Transform(m_max, matrix);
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
            radius =     fabsf(DirectX::XMVectorGetX(m_min));
            radius = max(fabsf(DirectX::XMVectorGetY(m_min)), radius);
            radius = max(fabsf(DirectX::XMVectorGetZ(m_min)), radius);

            radius =     fabsf(DirectX::XMVectorGetX(m_max));
            radius = max(fabsf(DirectX::XMVectorGetY(m_max)), radius);
            radius = max(fabsf(DirectX::XMVectorGetZ(m_max)), radius);
        }
        else
        {
            radius = 0.0f;
        }

        return radius;
    }

private:
    DirectX::XMVECTOR m_min;
    DirectX::XMVECTOR m_max;
    bool m_init;
};