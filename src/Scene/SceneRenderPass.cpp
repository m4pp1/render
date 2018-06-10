#include "stdafx.h"
#include "SceneRenderPass.h"

const char* GetSceneRenderPassName(SceneRenderPass pass)
{
    switch (pass)
    {
    case SceneRenderPass_Opaque:        return "Opaque pass";
    case SceneRenderPass_Transparent:   return "Transparent pass";
    }
    assert(false);
    return NULL;
}