#pragma once

#define DEFERRED_LIGHTING
//#define DEFERRED_LIGHTING_DEBUG_POS_BUFFER

#ifdef DEFERRED_LIGHTING // this uses normals, so we need deferred render
    //#define ANTI_ALIAS
#endif

//#define BLOOM

//#define CHROMATIC_SHIFT

#define TOON
