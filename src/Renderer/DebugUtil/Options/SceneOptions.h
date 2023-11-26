#pragma once

#include "Renderer/DebugUtil/Options/Options.h"

#ifdef DEBUG_OPTIONS
    #define SCENE_DEBUG
#endif

#ifdef SCENE_DEBUG
struct DebugSceneOptions
{
    bool RenderBounds = false;
    bool LogVisibilityStats = false;
};

extern DebugSceneOptions gDebugSceneOptions;
#endif
