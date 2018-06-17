#pragma once
#include "stdafx.h"

// TODO: this might be better off directly as a bitmask
enum SceneRenderPass
{
    SceneRenderPass_Opaque,
    SceneRenderPass_Transparent,

    num_SceneRenderPass
};

const char* GetSceneRenderPassName(SceneRenderPass pass);