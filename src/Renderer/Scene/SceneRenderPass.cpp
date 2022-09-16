#include "stdafx.h"
#include "Renderer/Scene/SceneRenderPass.h"

const char* GetSceneRenderPassName(SceneRenderPass pass)
{
    switch (pass)
    {
    case SceneRenderPass_Shadow:        return "Shadow pass";
    case SceneRenderPass_SkyBox:        return "SkyBox pass";
    case SceneRenderPass_Opaque:        return "Opaque pass";
    case SceneRenderPass_Transparent:   return "Transparent pass";
    case num_SceneRenderPass:           break;
    }
    assert(false);
    return NULL;
}