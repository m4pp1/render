#include "stdafx.h"
#include "SceneRenderPass.h"

const char* GetSceneRenderPassName(SceneRenderPass pass)
{
    switch (pass)
    {
    case SceneRenderPass_Opaque:        return "Opaque";
    case SceneRenderPass_Transparent:   return "Transparent";
    }
    assert(false);
    return NULL;
}