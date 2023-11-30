#pragma once

#include "Renderer/DebugUtil/Options/Options.h"

#ifdef DEBUG_OPTIONS
    #define SCENE_DEBUG
#endif

#ifdef SCENE_DEBUG
struct DebugSceneOptions
{
    bool RenderBounds = false;
    bool RenderNames = false;
    bool RenderLocators = false;
    bool RenderAtMax = false;

    bool LogVisibilityStats = false;

    bool SceneObjectVisibleTweak = false; // requires scene reload
};

extern DebugSceneOptions gDebugSceneOptions;
#endif
