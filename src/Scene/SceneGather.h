#pragma once
#include "stdafx.h"
#include "SceneRenderPass.h"
#include "Device.h"

class SceneObject;

// data for one SceneObject
struct SceneObjectGatherData
{
    SceneObject*        m_sceneObject;
    ObjectRenderData    m_renderData;
    // TODO: sort key goes here (or possibly in ObjectRenderData)
};
typedef std::vector<SceneObjectGatherData> ObjectGatherDataVector;

// data for one pass
struct ScenePassGatherData
{
    ObjectGatherDataVector m_objects;
};

// all passes
struct SceneGatherData
{
    ScenePassGatherData m_pass[num_SceneRenderPass];
};