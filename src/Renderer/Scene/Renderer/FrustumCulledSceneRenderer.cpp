#include "stdafx.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/DeviceTimer.h"
#include "System/Log.h"
#include "System/Timer.h"

// enable sortkey sorting
#define SCENERENDER_SORTING

// enable debug stats (TODO: this should probably get rendered somewhere)
//#define SCENERENDER_DEBUG_STATS

//#define SCENERENDERER_DEBUG_TIMER

// render bounds of all objects for testing
const bool DebugRender_Bounds = false;

// try to avoid dynamic allocation
const size_t ReservedObjects = 1024;

FrustumCulledSceneRenderer::FrustumCulledSceneRenderer()
{
    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].m_objects.reserve(ReservedObjects);
}

void FrustumCulledSceneRenderer::Init(Camera* camera, SceneObject* root)
{
    Frustum frustum(*camera);

    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].m_objects.clear();

    Timer timer;
    Gather(camera, frustum, root, glm::identity_matrix());
    float time = timer.Update();
    FrameStatsHelper::Get().SetGatherTime(time);
#ifdef SCENERENDERER_DEBUG_TIMER
    Log("Gather() took %.04f ms\n", time);
#endif

#ifdef SCENERENDER_DEBUG_STATS
    struct Recurse
    {
        static void Visit(SceneObject* object, int& total)
        {
            total++;
            for (SceneObject* child : object->m_children)
                Visit(child, total);
        }
    };

    int numObjects = 0;
    Recurse::Visit(root, numObjects);

    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        Log("pass %d: %d/%d visible\n", pass, m_sceneGatherData.m_pass[pass].m_objects.size(), numObjects);
#endif

#ifdef SCENERENDER_SORTING
    struct Help
    {
        static bool less(const SceneObjectGatherData& left, const SceneObjectGatherData& right)
        {
            return left.m_sortKey < right.m_sortKey;
        }
    };

    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
    {
        ObjectGatherDataVector& objects = m_sceneGatherData.m_pass[pass].m_objects;
        std::sort(objects.begin(), objects.end(), Help::less);
    }
#endif
}

void FrustumCulledSceneRenderer::Gather(Camera* camera, const Frustum& frustum, SceneObject* sceneObject, const glm::matrix& parentMatrix)
{
    const glm::matrix& worldMatrix = glm::mul(sceneObject->GetLocalMatrix(), parentMatrix);

    if (PassedFrustumTest(frustum, sceneObject, worldMatrix))
    {
        SceneObjectGatherData objectGatherData;

        objectGatherData.m_sortKey = sceneObject->GetSortKey();
        objectGatherData.m_sceneObject = sceneObject;
        if (sceneObject->GatherObjectRenderData(camera, worldMatrix, objectGatherData.m_renderData))
        {
            // TODO: if the shadow pass remains a separate SceneRendererPass then we need to rework this so it can only gather for a subset of passes
            //       (ie. ShadowSceneRendererPass only gathers shadows, Forward/DeferredSceneRendererPass skip shadows).
            //       if not, we need to find a way to get per-pass cameras in
            const int objectPassMask = sceneObject->m_sceneRenderPassMask;
            for (int pass = 0, testPassMask = 1; pass < num_SceneRenderPass; ++pass, testPassMask <<= 1)
            {
                if (objectPassMask & testPassMask)
                {
                    ScenePassGatherData& passGatherData = m_sceneGatherData.m_pass[pass];
                    passGatherData.m_objects.push_back(objectGatherData);
                }
            }
        }
    }

    // TODO: can we make the visitor code common somehow?
    const SceneObject::SceneObjectList& children = sceneObject->m_children;
    for (SceneObject::SceneObjectList::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        Gather(camera, frustum, *iter, worldMatrix);
    }
}

bool FrustumCulledSceneRenderer::PassedFrustumTest(const Frustum& frustum, SceneObject* sceneObject, const glm::matrix& worldMatrix) const
{
    //if (strcmp(sceneObject->GetName().c_str(), "bob.md5mesh-obj0"))
    //    return true; // pass for everything but our test object

    const Bounds& localBounds = sceneObject->GetLocalBounds();
    Bounds worldBounds = localBounds.Transform(worldMatrix);
    bool passed;

    switch (m_cullTest)
    {
    case ECullTest_Point:
        passed = frustum.Test(worldBounds.CalcCentre(), worldBounds.CalcRadius());
        break;

    case ECullTest_BoundBox:
        passed = frustum.Test(worldBounds);
        break;
    }

    if (DebugRender_Bounds && passed)
    {
        const glm::vec3& centre = worldBounds.CalcCentre();

        DebugText::Render3D(sceneObject->GetName().c_str(), centre, glm::vec4(1, 1, 1, 1));

        if (m_cullTest == ECullTest_Point)
            DebugSphere::Queue(centre, worldBounds.CalcRadius(), true);

        DebugBounds::Queue(localBounds, worldMatrix, true);
    }

    return passed;
}

void FrustumCulledSceneRenderer::RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const
{
    const ScenePassGatherData& passGatherData = m_sceneGatherData.m_pass[sceneRenderPass];

    for (ObjectGatherDataVector::const_iterator iter = passGatherData.m_objects.begin(); iter != passGatherData.m_objects.end(); ++iter)
    {
        const SceneObjectGatherData& data = *iter;

        data.m_sceneObject->RenderObject(device, data.m_renderData, sceneRenderPass);
    }
}