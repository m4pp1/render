#include "stdafx.h"
#include "Renderer/Scene/Renderer/FrustumCulledSceneRenderer.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/DebugUtil/Options/SceneOptions.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/DeviceTimer.h"
#include "System/Log.h"
#include "System/Timer.h"

// enable sortkey sorting
#define SCENERENDER_SORTING

//#define SCENERENDERER_DEBUG_TIMER

// try to avoid dynamic allocation
const size_t ReservedObjects = 1024;

FrustumCulledSceneRenderer::FrustumCulledSceneRenderer()
{
    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].m_objects.reserve(ReservedObjects);
}

void FrustumCulledSceneRenderer::Init(Camera* camera, SceneObject* root, const int sceneRenderPassCullMask)
{
    Frustum frustum(*camera);

    for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        m_sceneGatherData.m_pass[pass].Reset();

    Timer timer;
    Gather(camera, sceneRenderPassCullMask, frustum, root, glm::identity_matrix());
    float time = timer.Update();
    FrameStatsHelper::Get().SetGatherTime(time);
#ifdef SCENERENDERER_DEBUG_TIMER
    Log("Gather() took %.04f ms\n", time);
#endif

    #ifdef SCENE_DEBUG
    {
        struct Recurse
        {
            static void Visit(SceneObject* object, int& numInScene)
            {
                numInScene++;
                for (SceneObject* child : object->m_children)
                    Visit(child, numInScene);
            }
        };

        int numInScene = 0;
        Recurse::Visit(root, numInScene);

        for (int pass = 0; pass < num_SceneRenderPass; ++pass)
        {
            int numDrawn = m_sceneGatherData.m_pass[pass].m_objects.size();
            int numInPass = m_sceneGatherData.m_pass[pass].m_numCulled + numDrawn;
            FrameStatsHelper::Get().AddCullResults(numDrawn, numInPass); // overview

            if (gDebugSceneOptions.LogVisibilityStats)
                Log("pass %d: %d/%d drawn (%d objects total)\n", pass, numDrawn, numInPass, numInScene); // detailed per scene, per pass results
        }
    }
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

void FrustumCulledSceneRenderer::Gather(Camera* camera, const int sceneRenderPassCullMask, const Frustum& frustum, SceneObject* sceneObject, const glm::matrix& parentMatrix)
{
    const glm::matrix& worldMatrix = glm::mul(sceneObject->GetLocalMatrix(), parentMatrix);
    const int objectPassMask = sceneObject->m_sceneRenderPassMask;

    if (PassedFrustumTest(frustum, sceneObject, worldMatrix))
    {
        SceneObjectGatherData objectGatherData;

        objectGatherData.m_sortKey = sceneObject->GetSortKey();
        objectGatherData.m_sceneObject = sceneObject;
        if (sceneObject->GatherObjectRenderData(camera, worldMatrix, objectGatherData.m_renderData))
        {
            for (int pass = 0, testPassMask = 1; pass < num_SceneRenderPass; ++pass, testPassMask <<= 1)
            {
                if ((testPassMask & sceneRenderPassCullMask) & objectPassMask)
                {
                    ScenePassGatherData& passGatherData = m_sceneGatherData.m_pass[pass];
                    passGatherData.m_objects.push_back(objectGatherData);
                }
            }
        }
    }
    else
    {
        for (int pass = 0, testPassMask = 1; pass < num_SceneRenderPass; ++pass, testPassMask <<= 1)
            if ((testPassMask & sceneRenderPassCullMask) & objectPassMask)
                m_sceneGatherData.m_pass[pass].m_numCulled++;
    }

    // TODO: can we make the visitor code common somehow?
    const SceneObject::SceneObjectList& children = sceneObject->m_children;
    for (SceneObject::SceneObjectList::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        Gather(camera, sceneRenderPassCullMask, frustum, *iter, worldMatrix);
    }
}

bool FrustumCulledSceneRenderer::PassedFrustumTest(const Frustum& frustum, SceneObject* sceneObject, const glm::matrix& worldMatrix) const
{
    //if (strcmp(sceneObject->GetName().c_str(), "bob.md5mesh-obj0"))
    //    return true; // pass for everything but our test object

    const Bounds& localBounds = sceneObject->GetLocalBounds();
    assert(localBounds.IsInitialised());

    if (localBounds.IsNull())
        return true; // workaround for 'root' (and Resource holders), which doesn't set bounds. we could init them to full size instead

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

    #ifdef SCENE_DEBUG
    if (gDebugSceneOptions.RenderBounds && passed)
    {
        const glm::vec3& centre = worldBounds.CalcCentre();

        DebugText::Queue3D(sceneObject->GetName().c_str(), centre, glm::vec4(1, 1, 1, 1));

        if (m_cullTest == ECullTest_Point)
            DebugSphere::Queue(centre, worldBounds.CalcRadius(), true);

        DebugBounds::Queue(localBounds, worldMatrix, true);
    }
    #endif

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