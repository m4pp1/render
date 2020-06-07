#pragma once
#include "stdafx.h"

#ifdef _WINDOWS
    //#define HACK_TRANSFORM
    //#define HACK_MUL
#endif

#if defined(HACK_TRANSFORM) || defined(HACK_MUL)
    #include <DirectXMath.h>
#endif

namespace glm
{
    struct FlatMatrix { float m[4][4]; };
    struct FlatVector { float v[4]; };

    inline void Transform(const matrix& mat, const vec4& vec, vec4& result)
    {
        const FlatMatrix& flatm = (const FlatMatrix&)mat;
        const FlatVector& flatv = (const FlatVector&)vec;

        result.x = flatm.m[0][0] * flatv.v[0] + flatm.m[0][1] * flatv.v[1] + flatm.m[0][2] * flatv.v[2] + flatm.m[0][3] * flatv.v[3];
        result.y = flatm.m[1][0] * flatv.v[0] + flatm.m[1][1] * flatv.v[1] + flatm.m[1][2] * flatv.v[2] + flatm.m[1][3] * flatv.v[3];
        result.z = flatm.m[2][0] * flatv.v[0] + flatm.m[2][1] * flatv.v[1] + flatm.m[2][2] * flatv.v[2] + flatm.m[2][3] * flatv.v[3];
        result.w = flatm.m[3][0] * flatv.v[0] + flatm.m[3][1] * flatv.v[1] + flatm.m[3][2] * flatv.v[2] + flatm.m[3][3] * flatv.v[3];
    }

    inline void InverseTransform(const matrix& mat, const vec4& vec, vec4& result)
    {
        const FlatMatrix& flatm = (const FlatMatrix&)mat;
        const FlatVector& flatv = (const FlatVector&)vec;

        result.x = flatm.m[0][0] * flatv.v[0] + flatm.m[1][0] * flatv.v[1] + flatm.m[2][0] * flatv.v[2] + flatm.m[3][0] * flatv.v[3];
        result.y = flatm.m[0][1] * flatv.v[0] + flatm.m[1][1] * flatv.v[1] + flatm.m[2][1] * flatv.v[2] + flatm.m[3][1] * flatv.v[3];
        result.z = flatm.m[0][2] * flatv.v[0] + flatm.m[1][2] * flatv.v[1] + flatm.m[2][2] * flatv.v[2] + flatm.m[3][2] * flatv.v[3];
        result.w = flatm.m[0][3] * flatv.v[0] + flatm.m[1][3] * flatv.v[1] + flatm.m[2][3] * flatv.v[2] + flatm.m[3][3] * flatv.v[3];
    }

    // TODO: clearly this is absurd, but i need to replicate XMVector3TransformCoord(). likely i'll write a custom multiplier
    // notes:
    // - XMVector3TransformCoord()  ignores .w and uses 1, output.w=1
    // - XMVector3TransformNormal() ignores .w and uses 0, output.w=1
    // - XMVector3Transform() uses .w and may return in .w
    inline glm::vec3 transform(const glm::vec3& vec, const glm::matrix& matrix)
    {
#ifdef HACK_TRANSFORM
        // called most heavily from DebugText::Render2D()
        const DirectX::XMMATRIX& dxMatrix = (const DirectX::XMMATRIX&)matrix;
        const DirectX::XMVECTOR dxVectorIn = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&vec);
        const DirectX::XMVECTOR dxVectorOut = DirectX::XMVector3TransformCoord(dxVectorIn, dxMatrix);
        glm::vec3 out;
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&out, dxVectorOut);
        return out;
#elif 1
        glm::vec4 vec4(vec.x, vec.y, vec.z, 1);
        glm::vec4 out4;
        //Transform(glm::transpose(matrix), vec4, out4);
        InverseTransform(matrix, vec4, out4);
        assert(vec4.w);
        return glm::vec3(
            out4.x / out4.w,
            out4.y / out4.w,
            out4.z / out4.w);
#else
        glm::vec4 vec4(vec.x, vec.y, vec.z, 1);
        vec4 = vec4 * glm::transpose(matrix); 
        // i suspect we rarely need the /w, but we when perspective matrix is involved as [3][3]!=1, broke on DebugText
        assert(vec4.w);
        return glm::vec3(
            vec4.x / vec4.w, 
            vec4.y / vec4.w, 
            vec4.z / vec4.w);
#endif
    }

    // note: logic flipped to dx style
    inline glm::matrix mul(const glm::matrix& left, const glm::matrix& right)
    {
#ifdef HACK_MUL
        // not quite sure. is called during Gather() but that seems ok
        // so i think it's tiled lighting
        const DirectX::XMMATRIX& l = (const DirectX::XMMATRIX&)left;
        const DirectX::XMMATRIX& r = (const DirectX::XMMATRIX&)right;
        DirectX::XMMATRIX ret = l * r;

        return (glm::matrix&)ret;
#else
        return right * left;
#endif
    }

    inline void matrix_clear_translation(glm::matrix& matrix)
    {
        matrix[3] = glm::vec4(0, 0, 0, 1);
    }
}