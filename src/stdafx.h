// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently
//

#pragma once

#include "targetver.h"

#define _USE_MATH_DEFINES

#define WIN32_LEAN_AND_MEAN             // Exclude rarely-used stuff from Windows headers
// Windows Header Files:
#include <windows.h>

// C RunTime Header Files
#include <stdlib.h>
#include <malloc.h>
#include <memory.h>
#include <tchar.h>


// TODO: reference additional headers your program requires here
#include <assert.h>

//#if 0
#include <DirectXMath.h> // XMFLOAT3
//#else
#include "contrib/glm/vec3.hpp"
#include "contrib/glm/vec4.hpp"
#include "contrib/glm/mat4x4.hpp"
#include "contrib/glm/trigonometric.hpp"
#include "contrib/glm/ext.hpp"
#include "contrib/glm/gtx/euler_angles.hpp"
#include "contrib/glm/gtx/rotate_vector.hpp"
namespace glm
{
    typedef mat4x4 matrix;

    inline mat4x4 identity_matrix() { return glm::identity<glm::matrix>(); };

    inline glm::vec3 transform(const glm::vec3& vec, const glm::matrix& matrix)
    {
        glm::vec4 vec4(vec.x, vec.y, vec.z, 1);
        vec4 = vec4 * glm::transpose(matrix); // TODO: clearly this is absurd, but i need to replicate XMVector3TransformCoord(). likely i'll write a custom function
        return glm::vec3(vec4.x, vec4.y, vec4.z);
    }

    // note: logic flipped to dx style
    inline glm::matrix mul(const glm::matrix& left, const glm::matrix& right)
    {
        return right * left;
    }
}
//#endif

#include <vector>
#include <list>
#include <map>
#include <array>

// we'll use std::min(), std::max() rather than the c macro versions
// also pull std::numeric_limits<float>::max() from algorithm
#undef min
#undef max
#include <limits>
#include <algorithm>

// shared_ptr, unique_ptr etc
#include <memory>

// workaround for classes which have a DirectX::XMMATRIX member
// this forces '__declspec(align(16))' but win32 aligns to 8 bytes.
// classes which need alignment should derive from this, eg. AlignedAllocationPolicy<16>
// http://www.gamedev.net/topic/662047-need-some-help-cant-figure-out-whats-wrong/
template<size_t Alignment> class AlignedAllocationPolicy
{
public:
#if _WIN32 // issue does not occur in _WIN64, presumably it uses 16 byte aligned heap by default
    static void* operator new(size_t size)
    {
        return _aligned_malloc(size, Alignment);
    }

    static void operator delete(void* memory)
    {
        _aligned_free(memory);
    }
#endif
};
typedef AlignedAllocationPolicy<16> AlignedClass;

//
#define ARRAY_SIZE(x) (sizeof(x) / sizeof(x[0]))

// assertm() as assert.h but with a message with varargs
#ifdef NDEBUG
    #define assertm(expression, format, ...) ((void)0)
#else
    void _assertm(const wchar_t* file, unsigned int line, const char* expr, const char* format, ...);

    // wrap each string param in _CRT_WIDE() for wide versions, then change char* to wchar_t*
    #define assertm(expression, format, ...) (void)(                                                                    \
                (!!(expression)) ||                                                                                     \
                (_assertm(_CRT_WIDE(__FILE__), (unsigned)(__LINE__), (#expression), format, __VA_ARGS__), 0)   \
            )

#endif
