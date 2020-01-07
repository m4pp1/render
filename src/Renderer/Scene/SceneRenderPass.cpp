#include "stdafx.h"
#include "Renderer/Scene/SceneRenderPass.h"

const char* GetSceneRenderPassName(SceneRenderPass pass)
{
    switch (pass)
    {
    case SceneRenderPass_SkyBox:        return "SkyBox pass";
    case SceneRenderPass_Opaque:        return "Opaque pass";
    case SceneRenderPass_Transparent:   return "Transparent pass";
    }
    assert(false);
    return NULL;
}