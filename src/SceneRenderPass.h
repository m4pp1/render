#pragma once
#include "stdafx.h"

enum SceneRenderPass
{
    SceneRenderPass_Opaque,
    SceneRenderPass_Transparent,

    num_SceneRenderPass
};

const char* GetSceneRenderPassName(SceneRenderPass pass);