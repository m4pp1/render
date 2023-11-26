#pragma once

#include "Renderer/DebugUtil/Options/Options.h"

#ifdef DEBUG_OPTIONS
    #define LIGHT_DEBUG
#endif

#ifdef LIGHT_DEBUG
struct DebugLightOptions
{
    bool RenderMarkers = false;
};

extern DebugLightOptions gDebugLightOptions;
#endif
