#pragma once
#include "stdafx.h"

namespace glm
{
    // TODO: clearly this is absurd, but i need to replicate XMVector3TransformCoord(). likely i'll write a custom multiplier
    // notes:
    // - XMVector3TransformCoord()  ignores .w and uses 1, output.w=1
    // - XMVector3TransformNormal() ignores .w and uses 0, output.w=1
    // - XMVector3Transform() uses .w and may return in .w
    inline glm::vec3 transform(const glm::vec3& vec, const glm::matrix& matrix)
    {
        glm::vec4 vec4(vec.x, vec.y, vec.z, 1);
        vec4 = vec4 * glm::transpose(matrix); 
        // i suspect we rarely need the /w, but we when perspective matrix is involved as [3][3]!=1, broke on DebugText
        assert(vec4.w);
        return glm::vec3(
            vec4.x / vec4.w, 
            vec4.y / vec4.w, 
            vec4.z / vec4.w);
    }

    // note: logic flipped to dx style
    inline glm::matrix mul(const glm::matrix& left, const glm::matrix& right)
    {
        return right * left;
    }

    inline void matrix_clear_translation(glm::matrix& matrix)
    {
        matrix[3] = glm::vec4(0, 0, 0, 1);
    }
}