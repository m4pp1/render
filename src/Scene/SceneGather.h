#pragma once
#include "stdafx.h"
#include "SceneRenderPass.h"

class SceneObject;

// data for one SceneObject
struct SceneObjectGatherData
{
    SceneObject* m_sceneObject;
    DirectX::XMMATRIX m_worldMatrix;
    float m_fade;
    // TODO: sort key goes here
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