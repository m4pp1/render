#pragma once
#include "stdafx.h"

#ifdef _WINDOWS
    #define GLM_VALIDATE

    //#define HACK_TRANSFORM
    //#define HACK_MUL

    #define SWAP_TRANSFORM_INV_TRANSFORM
#endif

#if defined(HACK_TRANSFORM) || defined(HACK_MUL)
    #include <DirectXMath.h>
#endif

namespace glm
{
    struct FlatMatrix { float m[4][4]; };
    struct FlatVector { float v[4]; };

    #ifdef SWAP_TRANSFORM_INV_TRANSFORM
    inline void InverseTransform(const matrix& mat, const vec4& vec, vec4& result)
    #else
    inline void Transform(const matrix& mat, const vec4& vec, vec4& result)
    #endif
    {
        // this matches type_mat4x4.inl's commented out code for 
        // GLM_FUNC_QUALIFIER typename mat<4, 4, T, Q>::row_type operator* (
        //  typename mat<4, 4, T, Q>::col_type const& v,
        //  mat<4, 4, T, Q> const& m )
        // ie. vec4& operator*(vec4& v, matrix& m);
        const FlatMatrix& flatm = (const FlatMatrix&)mat;
        const FlatVector& flatv = (const FlatVector&)vec;

        result.x = flatm.m[0][0] * flatv.v[0] + flatm.m[0][1] * flatv.v[1] + flatm.m[0][2] * flatv.v[2] + flatm.m[0][3] * flatv.v[3];
        result.y = flatm.m[1][0] * flatv.v[0] + flatm.m[1][1] * flatv.v[1] + flatm.m[1][2] * flatv.v[2] + flatm.m[1][3] * flatv.v[3];
        result.z = flatm.m[2][0] * flatv.v[0] + flatm.m[2][1] * flatv.v[1] + flatm.m[2][2] * flatv.v[2] + flatm.m[2][3] * flatv.v[3];
        result.w = flatm.m[3][0] * flatv.v[0] + flatm.m[3][1] * flatv.v[1] + flatm.m[3][2] * flatv.v[2] + flatm.m[3][3] * flatv.v[3];
    }

    #ifdef SWAP_TRANSFORM_INV_TRANSFORM
    inline void Transform(const matrix& mat, const vec4& vec, vec4& result)
    #else
    inline void InverseTransform(const matrix& mat, const vec4& vec, vec4& result)
    #endif
    {
        // this matches type_mat4x4.inl's commented out code for 
        // GLM_FUNC_QUALIFIER typename mat<4, 4, T, Q>::col_type operator* (
        //  mat<4, 4, T, Q> const& m,
        //  typename mat<4, 4, T, Q>::row_type const& v )
        // ie. vec4 operator*(matrix4x4& m, vec4& v);
        // 
        // glm is column major (DirectXMath is row major)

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
        // called most heavily from DebugText::Queue2D()
        const DirectX::XMMATRIX& dxMatrix = (const DirectX::XMMATRIX&)matrix;
        const DirectX::XMVECTOR dxVectorIn = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&vec);
        const DirectX::XMVECTOR dxVectorOut = DirectX::XMVector3TransformCoord(dxVectorIn, dxMatrix);
        glm::vec3 out;
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&out, dxVectorOut);
        return out;
#elif 1
        glm::vec4 vec4(vec.x, vec.y, vec.z, 1);
        glm::vec4 out4;

        #ifdef SWAP_TRANSFORM_INV_TRANSFORM
        Transform(matrix, vec4, out4);
        #else
        // following two statements are equivalent
        Transform(glm::transpose(matrix), vec4, out4);
        //InverseTransform(matrix, vec4, out4);
        #endif

        glm::vec4 test = matrix * vec4; // TODO: we should be able to move this code and the validation into Transform()
        for (int i = 0; i < test.length(); ++i)
        {
            float d = abs(out4[i] - test[i]);
            assert(d < 0.0001f);
        }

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

    // clearly we could outperform this with intrinsics, but this is good enough for now and portable
    inline void MatrixMul(const glm::matrix& m1, const glm::matrix& m2, glm::matrix& result)
    {
        #ifdef GLM_VALIDATE
        const vec4& A0 = (const vec4&)m1[0];
        const vec4& A1 = (const vec4&)m1[1];
        const vec4& A2 = (const vec4&)m1[2];
        const vec4& A3 = (const vec4&)m1[3];

        const vec4& B0 = (const vec4&)m2[0];
        const vec4& B1 = (const vec4&)m2[1];
        const vec4& B2 = (const vec4&)m2[2];
        const vec4& B3 = (const vec4&)m2[3];

        // Result[0] = SrcA0 * SrcB0[0] + SrcA1 * SrcB0[1] + SrcA2 * SrcB0[2] + SrcA3 * SrcB0[3];
        result[0].x = A0.x * B0.x + A1.x * B0.y + A2.x * B0.z + A3.x * B0.w;
        result[0].y = A0.y * B0.x + A1.y * B0.y + A2.y * B0.z + A3.y * B0.w;
        result[0].z = A0.z * B0.x + A1.z * B0.y + A2.z * B0.z + A3.z * B0.w;
        result[0].w = A0.w * B0.x + A1.w * B0.y + A2.w * B0.z + A3.w * B0.w;

        // Result[1] = SrcA0 * SrcB1[0] + SrcA1 * SrcB1[1] + SrcA2 * SrcB1[2] + SrcA3 * SrcB1[3];
        result[1].x = A0.x * B1.x + A1.x * B1.y + A2.x * B1.z + A3.x * B1.w;
        result[1].y = A0.y * B1.x + A1.y * B1.y + A2.y * B1.z + A3.y * B1.w;
        result[1].z = A0.z * B1.x + A1.z * B1.y + A2.z * B1.z + A3.z * B1.w;
        result[1].w = A0.w * B1.x + A1.w * B1.y + A2.w * B1.z + A3.w * B1.w;

        // Result[2] = SrcA0 * SrcB2[0] + SrcA1 * SrcB2[1] + SrcA2 * SrcB2[2] + SrcA3 * SrcB2[3];
        result[2].x = A0.x * B2.x + A1.x * B2.y + A2.x * B2.z + A3.x * B2.w;
        result[2].y = A0.y * B2.x + A1.y * B2.y + A2.y * B2.z + A3.y * B2.w;
        result[2].z = A0.z * B2.x + A1.z * B2.y + A2.z * B2.z + A3.z * B2.w;
        result[2].w = A0.w * B2.x + A1.w * B2.y + A2.w * B2.z + A3.w * B2.w;

        // Result[3] = SrcA0 * SrcB3[0] + SrcA1 * SrcB3[1] + SrcA2 * SrcB3[2] + SrcA3 * SrcB3[3];
        result[3].x = A0.x * B3.x + A1.x * B3.y + A2.x * B3.z + A3.x * B3.w;
        result[3].y = A0.y * B3.x + A1.y * B3.y + A2.y * B3.z + A3.y * B3.w;
        result[3].z = A0.z * B3.x + A1.z * B3.y + A2.z * B3.z + A3.z * B3.w;
        result[3].w = A0.w * B3.x + A1.w * B3.y + A2.w * B3.z + A3.w * B3.w;

        glm::matrix result2;
        result2 = m1 * m2;
        for(int i = 0; i < m1.length(); ++i)
        {
            const glm::vec4& ria = result [i];
            const glm::vec4& rib = result2[i];

            for (int j = 0; j < ria.length(); j++)
            {
                float d = fabs(ria[j] - rib[j]);
                assert(d < 0.0001f);
            }
        }
        #else
        result = m1 * m2;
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
#elif 1
        glm::matrix result;
        MatrixMul(right, left, result);
        return result;
#else
        return right * left;
#endif
    }

    inline void matrix_clear_translation(glm::matrix& matrix)
    {
        matrix[3] = glm::vec4(0, 0, 0, 1);
    }
}