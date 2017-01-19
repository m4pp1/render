#pragma once

#define USE_SRGB

#define DEFERRED_LIGHTING
//#define DEFERRED_LIGHTING_DEBUG_POS_BUFFER

#ifdef DEFERRED_LIGHTING // these use normals, so we need deferred render
    //#define TOON
    #define ANTI_ALIAS
#endif

//#define BLOOM

//#define CHROMATIC_SHIFT
