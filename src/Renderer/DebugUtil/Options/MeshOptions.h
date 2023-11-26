#pragma once

#include "Renderer/DebugUtil/Options/Options.h"

#ifdef DEBUG_OPTIONS
    #define MESH_DEBUG
#endif

#ifdef MESH_DEBUG
struct DebugMeshOptions
{
    bool    RenderSkeleton   = false; // individual flags are inside Skeleton.cpp
    float   BoneLocatorScale = 1.0f;
    float   BoneNameScale    = 1.0f;

    bool    RenderNormals    = false;
    float   NormalScale      = 0.5f;

    bool    HideGeom         = false;
};

extern DebugMeshOptions gDebugMeshOptions;
#endif
