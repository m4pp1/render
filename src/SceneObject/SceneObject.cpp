#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Scene/SceneVisTest.h"
#include "Scene/SceneGather.h"
#include "Device.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "Resources/Resources.h"

const bool SceneObjectDebug_RenderLocators = 0;
const bool SceneObjectDebug_RenderNames = 0;

SceneObject::SceneObject()
    :   m_isClone(false)
    ,   m_parent(NULL)
    ,   m_matrix(DirectX::XMMatrixIdentity())
    ,   m_sceneRenderPassMask(1 << SceneRenderPass_Opaque)
    ,   m_cullDist(std::numeric_limits<float>::max())
{
}

SceneObject::SceneObject(SceneObject* cloneSource)
    :   m_isClone(true)
    ,   m_name(cloneSource->m_name)
    ,   m_matrix(cloneSource->m_matrix)
    ,   m_sceneRenderPassMask(cloneSource->m_sceneRenderPassMask)
    ,   m_bounds(cloneSource->m_bounds)
    ,   m_cullDist(cloneSource->m_cullDist)
    ,   m_fadeDist(cloneSource->m_fadeDist)
{
}

SceneObject::~SceneObject()
{
    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        delete *iter;
    }
}

void SceneObject::AddChild(SceneObject* child)
{
    m_children.push_back(child);
    child->SetParent(this);
}

void SceneObject::RemoveChild(SceneObject* child)
{
    m_children.remove(child);
}

DirectX::XMMATRIX SceneObject::GetWorldMatrix() const
{
    if (m_parent)
    {
        return m_matrix * m_parent->GetWorldMatrix();
    }
    else
    {
        return m_matrix;
    }
}

void SceneObject::UpdateRecursive(Scene* scene, float dt)
{
    Update(scene, dt);

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->UpdateRecursive(scene, dt);
    }
}

// TODO: this is quite weird tbh, but we need to have the fade propogate to children of an imported object somehow
void SceneObject::SetCullAndFadeDistances(float cullDist, float fadeDist)
{
    m_cullDist = cullDist;
    m_fadeDist = fadeDist;

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->SetCullAndFadeDistances(cullDist, fadeDist);
    }
}

bool SceneObject::PassedFrustumTest(const SceneVisTest& visTest, const DirectX::XMMATRIX& worldMatrix) const
{
    #if 0 // point: just for proof of concept
    bool visible = visTest.IsVisible(worldMatrix.r[3], 0.5f);
    #else
    Bounds worldBounds = GetLocalBounds().Transform(worldMatrix);
    bool visible = visTest.IsVisible(worldBounds);
    #endif

    return visible;
}

bool SceneObject::PassedCullTest(Camera* camera, const DirectX::XMMATRIX& worldMatrix, float& fade) const
{
    const DirectX::XMMATRIX& cameraView = camera->GetViewMatrix();
    DirectX::XMMATRIX modelView = worldMatrix * cameraView;
    float z = DirectX::XMVectorGetZ(modelView.r[3]);

    if (z > m_cullDist)
        return false;

    fade = (z < m_fadeDist) ? 1.0f : (1.0f - ((z - m_fadeDist) / (m_cullDist - m_fadeDist)));
    return true;
}

// TODO: this feels like it should be in SceneGather.cpp/h, or at least Scene.cpp
void SceneObject::GatherRecursive(Camera* camera, const SceneVisTest& visTest, const DirectX::XMMATRIX& parentMatrix, SceneGatherData& gatherData)
{
    DirectX::XMMATRIX worldMatrix = m_matrix * parentMatrix;
    float fade;

    if (PassedFrustumTest(visTest, worldMatrix) && PassedCullTest(camera, worldMatrix, fade))
    {
        SceneObjectGatherData objectGatherData;
        objectGatherData.m_sceneObject = this;
        objectGatherData.m_renderData.m_worldMatrix = worldMatrix;
        objectGatherData.m_renderData.m_opacity = fade;

        for (int pass = 0, passMask = 1; pass < num_SceneRenderPass; ++pass, passMask <<= 1)
        {
            if (m_sceneRenderPassMask & passMask)
            {
                ScenePassGatherData& passGatherData = gatherData.m_pass[pass];
                passGatherData.m_objects.push_back(objectGatherData);
            }
        }
    }

    for (SceneObjectList::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->GatherRecursive(camera, visTest, worldMatrix, gatherData);
    }
}

void SceneObject::RenderObject(Device* device, const ObjectRenderData& data, const SceneRenderPass sceneRenderPass)
{
    const DirectX::XMMATRIX& worldMatrix = data.m_worldMatrix;

#ifdef DEBUG_USE_EVENT_MARKERS
    std::string eventText("object node:");
    eventText.append(m_name.c_str());
    ScopedDebugEvent scope(device, eventText.c_str());
#endif

    if (SceneObjectDebug_RenderLocators)
        Locators::Queue(worldMatrix);

    if (SceneObjectDebug_RenderNames)
        Text::Render3D(m_name.c_str(), worldMatrix.r[3], DirectX::XMFLOAT4(1, 1, 1, 1));

    Render(device, data, sceneRenderPass);
}