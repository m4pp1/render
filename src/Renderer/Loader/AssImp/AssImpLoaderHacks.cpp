#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpLoaderHacks.h"
#include "System/FileSystem.h"

AssImpLoaderHacks g_assImpLoaderHack;

void AssImpLoaderHack_Set(const char* sceneFilename)
{
    g_assImpLoaderHack = num_AssImpLoaderHacks;

    if (!strcmp(sceneFilename, "cube.fbx") ||
        !strcmp(sceneFilename, "cube.fbx"))
    {
        g_assImpLoaderHack = ClaraCubeWithDuplicatedVertices;
    }
    else if (!strcmp(sceneFilename, "Karen_Suit.dae"))
    {
        g_assImpLoaderHack = KarenMeshWithInvalidUVChannel;
    }
    else if (!strcmp(sceneFilename, "ladybug.fbx"))
    {
        g_assImpLoaderHack = LadyBirdMissingCubeMap;
    }
    else if (!strcmp(sceneFilename, "box.ms3d"))
    {
        g_assImpLoaderHack = UntexturedBox;
    }
    else if (!strcmp(sceneFilename, "Document1.dae"))
    {
        g_assImpLoaderHack = FXComposerSphere;
    }
    else if (!strcmp(sceneFilename, "Alex.FBX"))
    {
        g_assImpLoaderHack = AlexWithGarbageDiffuse;
    }
    else if (!strcmp(sceneFilename, "Lara_Croft.obj"))
    {
        g_assImpLoaderHack = LaraCroftNormalsMarkedAsHeightMaps;
    }
    else if (!strcmp(sceneFilename, "olga.obj"))
    {
        g_assImpLoaderHack = OlgaZeroSpecular;
    }
    else if (!strcmp(sceneFilename, "Cableender.fbx"))
    {
        g_assImpLoaderHack = KabelendeDubiousReflection;
    }
    else if (!strcmp(sceneFilename, "sponza.obj"))
    {
        g_assImpLoaderHack = Sponza;
    }
    else
    {
        std::string path = FileSystem::GetCWD();
        if (path.find("witcher3") != std::string::npos)
        {
            g_assImpLoaderHack = WitcherAsset;
        }
    }
}

AssImpLoaderHacks AssImpLoaderHack_Get()
{
    return g_assImpLoaderHack;
}
