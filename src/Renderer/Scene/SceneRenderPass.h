#pragma once
#include "stdafx.h"

// 'pass' is index
// 'passmask' is eg. (1 << SceneRenderPass_Opaque)
enum SceneRenderPass : int
{
    SceneRenderPass_Shadow,
    SceneRenderPass_SkyBox,
    SceneRenderPass_Opaque,
    SceneRenderPass_Transparent,

    num_SceneRenderPass
};

const char* GetSceneRenderPassName(SceneRenderPass pass);
