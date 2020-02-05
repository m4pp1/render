#pragma once
#include "stdafx.h"

enum AssImpLoaderHacks
{
    ClaraCubeWithDuplicatedVertices,
    KarenMeshWithInvalidUVChannel,
    LadyBirdMissingCubeMap,
    UntexturedBox,
    FXComposerSphere,
    AlexWithGarbageDiffuse,
    LaraCroftNormalsMarkedAsHeightMaps,
    OlgaZeroSpecular,
    WitcherAsset,
    KabelendeDubiousReflection,
    Sponza,

    num_AssImpLoaderHacks
};

void AssImpLoaderHack_Set(const char* sceneFilename);
AssImpLoaderHacks AssImpLoaderHack_Get();