#pragma once
#include "stdafx.h"

enum AssImpLoaderHacks
{
    ClaraCubeWithDuplicatedVertices,

    num_AssImpLoaderHacks
};

void AssImpLoaderHack_Set(const char* sceneFilename);
AssImpLoaderHacks AssImpLoaderHack_Get();