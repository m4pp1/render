#pragma once

#ifdef _DEBUG
    #define MESH_DEBUG
    //#define MESH_HIDE_GEOM
#endif

#ifdef MESH_DEBUG
struct DebugMeshOptions
{
    DebugMeshOptions();

    void    TweakRegister(class DebugGraphNode* Node);

    bool    RenderSkeleton; // individual flags are inside Skeleton.cpp
    float   BoneLocatorScale;
    float   BoneNameScale;

    bool    RenderNormals;
    float   NormalScale;

    bool    HideGeom;

};

extern DebugMeshOptions gDebugMeshOptions;
#endif
