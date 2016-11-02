#include "stdafx.h"
#include "Loader/AssImp/AssImpLoaderHacks.h"

AssImpLoaderHacks g_assImpLoaderHack;

void AssImpLoaderHack_Set(const char* sceneFilename)
{
    g_assImpLoaderHack = num_AssImpLoaderHacks;

    if (!strcmp(sceneFilename, "models\\cube\\cube.fbx"))
        g_assImpLoaderHack = ClaraCubeWithDuplicatedVertices;
}

AssImpLoaderHacks AssImpLoaderHack_Get()
{
    return g_assImpLoaderHack;
}