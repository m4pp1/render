// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently
//

#pragma once

#ifdef _WINDOWS
    #include "targetver.h"

    #define _USE_MATH_DEFINES // TODO: phase out, M_PI etc

    #define WIN32_LEAN_AND_MEAN             // Exclude rarely-used stuff from Windows headers
    #include <windows.h>
#else
    #ifdef NDEBUG
    #else
        #define _DEBUG
    #endif
#endif

#include "System/Types.h"

//
// C RunTime Header Files
//

#include <stdlib.h>
#include <malloc.h>
#include <memory.h>
#ifdef _WINDOWS
#include <tchar.h>
#endif
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef ANDROID
    // TODO: this is awful, but it's a quick fix
    #define sprintf_s sprintf
#endif

//
// maths
//

#include "contrib/glm/vec2.hpp"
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

    // helpers go in Maths/MiscGLM.h
}

//
// stl
//

#include <vector>
#include <list>
#include <map>
#include <array>
#include <string>

// non-vc filth
#ifdef ANDROID // strictly: !defined(_MSC_VER)
#define _stricmp(s1,s2) strcasecmp(s1,s2)
#endif

// we'll use std::min(), std::max() rather than the c macro versions
// also pull std::numeric_limits<float>::max() from algorithm
#undef min
#undef max
#include <limits>
#include <algorithm>

// shared_ptr, unique_ptr etc
#include <memory>

//
// legacy alignment (redundant after moving to glm, but keeping it (and it's dependencies) for now)
//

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
// misc
//

#define ARRAY_SIZE(x) (sizeof(x) / sizeof(x[0]))

//
// assertm() as assert.h but with a message with varargs
//

#ifdef NDEBUG
    #define assertm(expression, format, ...) ((void)0)
#else
    #ifdef _WINDOWS
    typedef wchar_t TAssertFile;
    #else
    #define _CRT_WIDE(x) (x) // HACK: more cruft
    typedef char TAssertFile;
    #endif

    void _assertm(const TAssertFile* file, unsigned int line, const char* expr, const char* format, ...);

    // wrap each string param in _CRT_WIDE() for wide versions, then change char* to wchar_t*
    // also had to add ## before __VA_ARGS__
    #define assertm(expression, format, ...) (void)(                                                                \
        (!!(expression)) ||                                                                                         \
                (_assertm(_CRT_WIDE(__FILE__), (unsigned)(__LINE__), (#expression), format, ##__VA_ARGS__), 0)      \
            )
#endif
