#pragma once
#include "stdafx.h"

#define GLM_VALIDATE_NATIVE // validate against previous handcoded implementation during vulkan port
#define GLM_NEW_FUNCS // goals 1/ follow dx (for lack of any other clarity) 2/ don't always use perspective divide, it's a waste << search for ifdefs
#ifdef GLM_NEW_FUNCS
    #define GLM_NEW_FUNCS_VALIDATE
#endif

#ifdef _WINDOWS
    #define GLM_VALIDATE_DXMATH // validate against pre-android when i used DirectXMath
#endif

#if defined(GLM_VALIDATE_DXMATH)
    #include <DirectXMath.h> 
#endif

namespace glm
{
    struct FlatMatrix { float m[4][4]; };
    struct FlatVector { float v[4]; };

    #if defined(GLM_VALIDATE_NATIVE) || defined(GLM_VALIDATE_DXMATH)
    inline void AssertVectorsMatch(const vec3& a, const vec3& b)
    {
        for (int i = 0; i < a.length(); ++i)
        {
            float d = abs(a[i] - b[i]);
            assert(d < 0.001f);
        }
    }
    inline void AssertMatricesMatch(const matrix& a, const matrix& b)
    {
        for (int i = 0; i < a.length(); ++i)
            AssertVectorsMatch(a[i], b[i]);
    }
    #endif

    inline void InverseTransform(const matrix& mat, const vec4& vec, vec4& result)
    {
        result = vec * mat;

        #ifdef GLM_VALIDATE_NATIVE
        // this matches type_mat4x4.inl's commented out code for 
        // GLM_FUNC_QUALIFIER typename mat<4, 4, T, Q>::row_type operator* (
        //  typename mat<4, 4, T, Q>::col_type const& v,
        //  mat<4, 4, T, Q> const& m )
        // ie. vec4& operator*(vec4& v, matrix& m);
        const FlatMatrix& flatm = (const FlatMatrix&)mat;
        const FlatVector& flatv = (const FlatVector&)vec;

        glm::vec4 result2;
        result2.x = flatm.m[0][0] * flatv.v[0] + flatm.m[0][1] * flatv.v[1] + flatm.m[0][2] * flatv.v[2] + flatm.m[0][3] * flatv.v[3];
        result2.y = flatm.m[1][0] * flatv.v[0] + flatm.m[1][1] * flatv.v[1] + flatm.m[1][2] * flatv.v[2] + flatm.m[1][3] * flatv.v[3];
        result2.z = flatm.m[2][0] * flatv.v[0] + flatm.m[2][1] * flatv.v[1] + flatm.m[2][2] * flatv.v[2] + flatm.m[2][3] * flatv.v[3];
        result2.w = flatm.m[3][0] * flatv.v[0] + flatm.m[3][1] * flatv.v[1] + flatm.m[3][2] * flatv.v[2] + flatm.m[3][3] * flatv.v[3];

        AssertVectorsMatch(result, result2);
        #endif
    }

    inline void Transform(const matrix& mat, const vec4& vec, vec4& result)
    {
        result = mat * vec;

        #ifdef GLM_VALIDATE_NATIVE
        // this matches type_mat4x4.inl's commented out code for 
        // GLM_FUNC_QUALIFIER typename mat<4, 4, T, Q>::col_type operator* (
        //  mat<4, 4, T, Q> const& m,
        //  typename mat<4, 4, T, Q>::row_type const& v )
        // ie. vec4 operator*(matrix4x4& m, vec4& v);
        // 
        // glm is column major (DirectXMath is row major)

        const FlatMatrix& flatm = (const FlatMatrix&)mat;
        const FlatVector& flatv = (const FlatVector&)vec;

        glm::vec4 result2;
        result2.x = flatm.m[0][0] * flatv.v[0] + flatm.m[1][0] * flatv.v[1] + flatm.m[2][0] * flatv.v[2] + flatm.m[3][0] * flatv.v[3];
        result2.y = flatm.m[0][1] * flatv.v[0] + flatm.m[1][1] * flatv.v[1] + flatm.m[2][1] * flatv.v[2] + flatm.m[3][1] * flatv.v[3];
        result2.z = flatm.m[0][2] * flatv.v[0] + flatm.m[1][2] * flatv.v[1] + flatm.m[2][2] * flatv.v[2] + flatm.m[3][2] * flatv.v[3];
        result2.w = flatm.m[0][3] * flatv.v[0] + flatm.m[1][3] * flatv.v[1] + flatm.m[2][3] * flatv.v[2] + flatm.m[3][3] * flatv.v[3];

        AssertVectorsMatch(result, result2);
        #endif
    }

    // per XMVector3TransformCoord(); force input .w=1 and includes perspective divide by /w
    #ifdef GLM_NEW_FUNCS
    inline glm::vec3 transformCoord(const glm::vec3& vec, const glm::matrix& matrix)
    #else
    inline glm::vec3 transform(const glm::vec3& vec, const glm::matrix& matrix)
    #endif
    {
        glm::vec4 vec4(vec.x, vec.y, vec.z, 1);
        glm::vec4 out4;

        Transform(matrix, vec4, out4);

        assert(out4.w);
        glm::vec3 result = glm::vec3(
            out4.x / out4.w,
            out4.y / out4.w,
            out4.z / out4.w);

        #ifdef GLM_VALIDATE_DXMATH
        {
            const DirectX::XMMATRIX& dxMatrix = (const DirectX::XMMATRIX&)matrix;
            const DirectX::XMVECTOR dxVectorIn = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&vec);
            const DirectX::XMVECTOR dxVectorOut = DirectX::XMVector3TransformCoord(dxVectorIn, dxMatrix);
            glm::vec3 out;
            DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&out, dxVectorOut);

            AssertVectorsMatch(result, (const glm::vec3&)out);
        }
        #endif

        return result;
    }

    #ifdef GLM_NEW_FUNCS
    // per XMVector3Transform(); force input .w=1, no perspective divide << if multiplying by perspective matrix, use TransformCoord() instead
    inline glm::vec3 transform(const glm::vec3& vec, const glm::matrix& matrix)
    {
        glm::vec4 vec4(vec.x, vec.y, vec.z, 1);
        glm::vec4 out4;
        Transform(matrix, vec4, out4);
        glm::vec3 result = glm::vec3(out4);

        #ifdef GLM_VALIDATE_DXMATH
        {
            const DirectX::XMMATRIX& dxMatrix = (const DirectX::XMMATRIX&)matrix;
            const DirectX::XMVECTOR dxVectorIn = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&vec);
            const DirectX::XMVECTOR dxVectorOut = DirectX::XMVector3Transform(dxVectorIn, dxMatrix);
            glm::vec3 out;
            DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&out, dxVectorOut);

            AssertVectorsMatch(result, (const glm::vec3&)out);
        }
        #endif

        return result;
    }

    // per XMVector3TransformNormal(); force input .w=0, no perspective divide
    inline glm::vec3 transformNormal(const glm::vec3& vec, const glm::matrix& matrix)
    {
        glm::vec4 vec4(vec.x, vec.y, vec.z, 0);
        glm::vec4 out4;
        Transform(matrix, vec4, out4);
        glm::vec3 result = glm::vec3(out4);

        #ifdef GLM_VALIDATE_DXMATH
        {
            const DirectX::XMMATRIX& dxMatrix = (const DirectX::XMMATRIX&)matrix;
            const DirectX::XMVECTOR dxVectorIn = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&vec);
            const DirectX::XMVECTOR dxVectorOut = DirectX::XMVector3TransformNormal(dxVectorIn, dxMatrix);
            glm::vec3 out;
            DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&out, dxVectorOut);

            AssertVectorsMatch(result, (const glm::vec3&)out);
        }
        #endif

        return result;;
    }
    #else
    inline glm::vec3 transformCoord(const glm::vec3& vec, const glm::matrix& matrix)
    {
        return transform(vec, matrix);
    }
    #endif

    // clearly we could outperform this with intrinsics, but this is good enough for now and portable
    inline void MatrixMul(const glm::matrix& m1, const glm::matrix& m2, glm::matrix& result)
    {
        result = m1 * m2;

        #ifdef GLM_VALIDATE_NATIVE
        const vec4& A0 = (const vec4&)m1[0];
        const vec4& A1 = (const vec4&)m1[1];
        const vec4& A2 = (const vec4&)m1[2];
        const vec4& A3 = (const vec4&)m1[3];

        const vec4& B0 = (const vec4&)m2[0];
        const vec4& B1 = (const vec4&)m2[1];
        const vec4& B2 = (const vec4&)m2[2];
        const vec4& B3 = (const vec4&)m2[3];

        glm::matrix result2;

        // Result[0] = SrcA0 * SrcB0[0] + SrcA1 * SrcB0[1] + SrcA2 * SrcB0[2] + SrcA3 * SrcB0[3];
        result2[0].x = A0.x * B0.x + A1.x * B0.y + A2.x * B0.z + A3.x * B0.w;
        result2[0].y = A0.y * B0.x + A1.y * B0.y + A2.y * B0.z + A3.y * B0.w;
        result2[0].z = A0.z * B0.x + A1.z * B0.y + A2.z * B0.z + A3.z * B0.w;
        result2[0].w = A0.w * B0.x + A1.w * B0.y + A2.w * B0.z + A3.w * B0.w;

        // Result[1] = SrcA0 * SrcB1[0] + SrcA1 * SrcB1[1] + SrcA2 * SrcB1[2] + SrcA3 * SrcB1[3];
        result2[1].x = A0.x * B1.x + A1.x * B1.y + A2.x * B1.z + A3.x * B1.w;
        result2[1].y = A0.y * B1.x + A1.y * B1.y + A2.y * B1.z + A3.y * B1.w;
        result2[1].z = A0.z * B1.x + A1.z * B1.y + A2.z * B1.z + A3.z * B1.w;
        result2[1].w = A0.w * B1.x + A1.w * B1.y + A2.w * B1.z + A3.w * B1.w;

        // Result[2] = SrcA0 * SrcB2[0] + SrcA1 * SrcB2[1] + SrcA2 * SrcB2[2] + SrcA3 * SrcB2[3];
        result2[2].x = A0.x * B2.x + A1.x * B2.y + A2.x * B2.z + A3.x * B2.w;
        result2[2].y = A0.y * B2.x + A1.y * B2.y + A2.y * B2.z + A3.y * B2.w;
        result2[2].z = A0.z * B2.x + A1.z * B2.y + A2.z * B2.z + A3.z * B2.w;
        result2[2].w = A0.w * B2.x + A1.w * B2.y + A2.w * B2.z + A3.w * B2.w;

        // Result[3] = SrcA0 * SrcB3[0] + SrcA1 * SrcB3[1] + SrcA2 * SrcB3[2] + SrcA3 * SrcB3[3];
        result2[3].x = A0.x * B3.x + A1.x * B3.y + A2.x * B3.z + A3.x * B3.w;
        result2[3].y = A0.y * B3.x + A1.y * B3.y + A2.y * B3.z + A3.y * B3.w;
        result2[3].z = A0.z * B3.x + A1.z * B3.y + A2.z * B3.z + A3.z * B3.w;
        result2[3].w = A0.w * B3.x + A1.w * B3.y + A2.w * B3.z + A3.w * B3.w;

        AssertMatricesMatch(result, result2);
        #endif

        #ifdef GLM_VALIDATE_DXMATH // note: l and r are swapped, because our caller did that too
        const DirectX::XMMATRIX& l = (const DirectX::XMMATRIX&)m2;
        const DirectX::XMMATRIX& r = (const DirectX::XMMATRIX&)m1;
        DirectX::XMMATRIX ret = l * r;
        const glm::matrix& retMtx = (const glm::matrix&)ret;
        AssertMatricesMatch(result, retMtx);
        #endif
    }

    // note: logic flipped to dx style
    inline glm::matrix mul(const glm::matrix& left, const glm::matrix& right)
    {
        glm::matrix result;
        MatrixMul(right, left, result);
        return result;
    }

    // i suspect this could be avoided by adding coord/normal implementations, see transform() comment above
    inline void matrix_clear_translation(glm::matrix& matrix)
    {
        matrix[3] = glm::vec4(0, 0, 0, 1);
    }
}