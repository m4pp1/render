#pragma once
#include "stdafx.h"
#include "Maths/MiscGLM.h"

class Bounds
{
public:
    // default copy ctor is fine

    Bounds()
        : m_init(false)
        , m_null(false)
    {
    }

    bool IsInitialised() const { return m_init; }
    bool IsNull() const { return m_null; }

    void Set(const glm::vec3& bmin, const glm::vec3& bmax)
    {
        m_init = true;
        m_min = bmin;
        m_max = bmax;
    }

    void SetNull() { m_init = m_null = true; }

    const glm::vec3& GetMin() const { return m_min; }
    const glm::vec3& GetMax() const { return m_max; }

    void Union(const glm::vec3& other)
    {
        if (m_init == false)
        {
            m_min = other;
            m_max = other;
        }
        else
        {
            m_min = glm::min(m_min, other);
            m_max = glm::max(m_max, other);
        }

        m_init = true;
    }

    void Union(const Bounds& other)
    {
        if (other.m_init)
        {
            if (m_init)
            {
                m_min = glm::min(m_min, other.m_min);
                m_max = glm::max(m_max, other.m_max);
            }
            else
            {
                m_min = other.m_min;
                m_max = other.m_max;
            }
            m_init = true;
        }
    }

    Bounds Transform(const glm::matrix& matrix) const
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
            glm::vec3 v1 = glm::transformCoord(m_min, matrix); // suspect we could get away with ::transform()
            glm::vec3 v2 = glm::transformCoord(m_max, matrix);

            ret.m_min = glm::min(v1, v2);
            ret.m_max = glm::max(v1, v2);
            #endif
        }

        return ret;
    }

    glm::vec3 CalcCentre() const
    {
        glm::vec3 extent = (m_max - m_min);
        glm::vec3 halfExtent = extent * glm::vec3(0.5f);
        glm::vec3 centre = halfExtent + m_min;

        glm::vec3 centre2 = (m_max - m_min) * glm::vec3(0.5f) + m_min;
        return centre;
    }

    float CalcRadius() const
    {
        float radius;

        if (m_init)
        {
            #if 1 // bounding may not be around centre
            glm::vec3 vCentre = CalcCentre();
            glm::vec3 vMin = m_min - vCentre;
            glm::vec3 vMax = m_min - vCentre; // TODO: *surely* this should be m_max?!
            #endif

            radius =          fabsf(vMin.x);
            radius = std::max(fabsf(vMin.y), radius);
            radius = std::max(fabsf(vMin.z), radius);

            radius =          fabsf(vMax.x);
            radius = std::max(fabsf(vMax.y), radius);
            radius = std::max(fabsf(vMax.z), radius);
        }
        else
        {
            radius = 0.0f;
        }

        return radius;
    }

    // taken from https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp
    // for use in Frustum tests
    glm::vec3 MinPointAlongNormal(const glm::vec4& n) const
    {
        #if 0
        const DirectX::XMVECTOR control = DirectX::XMVectorGreaterOrEqual(n, DirectX::XMVectorZero());
        return DirectX::XMVectorSelect(m_max, m_min, control);
        #else 
        // https://docs.microsoft.com/en-us/windows/win32/api/directxmath/nf-directxmath-xmvectorselect
        // If a component of Control is zero, the returned vector's corresponding component will be the first vector's component. 
        // If a component of Control is 0xFF, the returned vector's corresponding component will be the second vector's component
        const glm::vec4 control = glm::greaterThanEqual(n, glm::vec4(0));
        glm::vec3 ret;
        ret.x = (control.x == 0) ? m_max.x : m_min.x;
        ret.y = (control.y == 0) ? m_max.y : m_min.y;
        ret.z = (control.z == 0) ? m_max.z : m_min.z;
        return ret;
        #endif
    }

    glm::vec3 MaxPointAlongNormal(const glm::vec4& n) const
    {
        #if 0
        const DirectX::XMVECTOR control = DirectX::XMVectorGreaterOrEqual(n, DirectX::XMVectorZero());
        return DirectX::XMVectorSelect(m_min, m_max, control);
        #else       
        /*
        DirectX::XMVECTOR nVec = DirectX::XMLoadFloat4((DirectX::XMFLOAT4*)&n);
        DirectX::XMVECTOR vMin = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&m_min);
        DirectX::XMVECTOR vMax = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&m_max);

        const DirectX::XMVECTOR vControl = DirectX::XMVectorGreaterOrEqual(nVec, DirectX::XMVectorZero());
        const DirectX::XMVECTOR vOutput  = DirectX::XMVectorSelect(vMin, vMax, vControl);
        glm::vec3 result;
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&result, vOutput);
        */
        const glm::vec4 control = glm::greaterThanEqual(n, glm::vec4(0));
        glm::vec3 ret;
        ret.x = (control.x == 0) ? m_min.x : m_max.x;
        ret.y = (control.y == 0) ? m_min.y : m_max.y;
        ret.z = (control.z == 0) ? m_min.z : m_max.z;
        return ret;
        #endif
    }

private:
    glm::vec3 m_min;
    glm::vec3 m_max;
    bool m_init;
    bool m_null; // null bounds are designed to deliberately fail all bounds tests, but can still be recognised as initialised
};