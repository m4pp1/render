#pragma once

#define DEFERRED_LIGHTING

#ifdef DEFERRED_LIGHTING // this uses normals, so we need deferred render
    #define ANTI_ALIAS
#endif

#define BLOOM
