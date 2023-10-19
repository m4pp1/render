#include "stdafx.h"
#include "Renderer/Landscape/LandscapeSceneObject.h"
#include "Renderer/Landscape/Terrain.h"
#include "Renderer/Landscape/Water.h"
//#include "Renderer/Feature/PostProcess/PostProcessStack.h"
//#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "Renderer/Pass/Effects/GodRaysGraphNode.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/Scene/SceneFlags.h"
#include "Renderer/Scene/Scene.h"
#include "Renderer/View/ReflectionView.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Device.h"
#include "System/FileSystem.h"
#include "System/ConfigFile.h"
#include "Maths/MiscGLM.h"
#include "contrib/glm/gtx/intersect.hpp" // or glm/ext.hpp

#define USE_TERRAIN
#define USE_WATER
#define USE_SUN
#define USE_SKY
#define SKY_SHADER
//#define DEBUG_SKY

static float gFarZClamp = 15.0f;

//LandscapeSceneObject::LandscapeSceneObject(Device* device, const char* heightMap, const char* seaMask, WaterGraphNode* waterPass, GodRaysGraphNode* godRaysPass)
LandscapeSceneObject::LandscapeSceneObject(Device* device, const ConfigFile& config, WaterGraphNode* waterPass, GodRaysGraphNode* godRaysPass)
    : SceneObject()
    , m_scale(20.0f)
#if 0 // band testing
    , m_heightScale(0.1f)
#else
    , m_heightScale(1.0f)
#endif
    , m_skyScale(2.0f)
    , m_sunDistance(50.0f)
    , m_sunHeightBodge(0.7f)
    , m_sunScale(0.25f)
    , m_sunLuma(500.0f)
{
	SetName("Landscape");
    m_bounds.SetNull();

    //
    const ConfigFile::Section* landscapeSection = config.GetSection("landscape");
    const char* sunFilename = landscapeSection->GetValue("sun");

    //
    m_sceneRenderPassMask =
        (1 << SceneRenderPass_Shadow) |
        (1 << SceneRenderPass_SkyBox) |
        (1 << SceneRenderPass_Opaque) |
        (1 << SceneRenderPass_Transparent);

    // sky
#ifdef USE_SKY
    {
        // material
        GenericMaterialSetup matSetup;
        matSetup.m_name = "LandscapeSky";

#ifdef SKY_SHADER
#else
        GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
        #if 0//def DEBUG_SKY
        texSetup.Init("base/rgGradient.png");
        #else
        texSetup.Init("terrain/sky_daytime_blue.jpg"); // TODO_HARDCODE
        #endif
        matSetup.SetTexture(ShaderType_Frag, texSetup);
#endif

        // state and object
        RasteriserStateSetup rsSetup;
        DepthStencilStateSetup dsSetup;
        BlendStateSetup bsSetup;

        dsSetup.m_depthTest = false;
        dsSetup.m_stencilClear = true;

        rsSetup.m_cullMode = CullMode_Front;

#ifdef SKY_SHADER
        matSetup.AddConstantBuffer(/*4*/"cbData", ShaderType_Frag, &m_skyCBCopy, sizeof(m_skyCBCopy));

        std::vector<std::string> defines;
        defines.push_back("HAS_UV_CHANNEL_0");
        //defines.push_back("LIGHTING");
#endif

        m_sky = new UnitSphere(
            device, rsSetup, dsSetup, bsSetup, 
            32, 32, false, true, true, 
            &matSetup
#ifdef SKY_SHADER
            ,
            &defines,
            "GenericVertex.hlsl",
            "SkyPixel.hlsl"
#endif
        );

#ifdef SKY_SHADER
        m_skyCBCopy.m_skyHiColour = glm::vec3(0.00f, 0.12f, 1.00f);//DirectX::XMFLOAT3(0.25f, 0.44f, 0.72f);
        m_skyCBCopy.m_maxSkyLum = 0.6f;
        m_skyCBCopy.m_skyLoColour = glm::vec3(0.45f, 0.75f, 1.00f);//DirectX::XMFLOAT3(0.75f, 0.85f, 0.92f);
        m_skyCBCopy.m_maxCloudLum = 0.4f;

        m_skyCBCopy.m_tiling = 30.0f;
        m_skyCBCopy.m_time = 0;
        m_skyCBCopy.m_wTimeScale = 0.04f;
        m_skyCBCopy.m_wTimePeriod = 100.0f;
        m_skyCBCopy.m_uvTimeScale.x = 0.03f;
        m_skyCBCopy.m_uvTimeScale.y = 0.00f;
        m_skyCBCopy.m_horizonHigh = 0.87f;
        m_skyCBCopy.m_horizonLow = 0.73f;

        RegisterRangedFloat3("Landscape.Sky.Colour.Hi",             m_skyCBCopy.m_skyHiColour, TweakClass::AxisType_RGB, 0.0f, 1.0f);
        RegisterRangedFloat3("Landscape.Sky.Colour.Lo",             m_skyCBCopy.m_skyLoColour, TweakClass::AxisType_RGB, 0.0f, 1.0f);
        RegisterRangedFloat ("Landscape.Sky.Colour.MaxLum",         m_skyCBCopy.m_maxSkyLum, 0.0f, 1.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.MaxLum",          m_skyCBCopy.m_maxCloudLum, 0.0f, 1.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.Tiling",          m_skyCBCopy.m_tiling, 1.0f, 45.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.wTimeScale",      m_skyCBCopy.m_wTimeScale,  0.0f, 1000.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.wTimePeriod",     m_skyCBCopy.m_wTimePeriod, 0.0f, 1000.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.uTimeScale",      m_skyCBCopy.m_uvTimeScale.x, 0.0f, 1.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.vTimeScale",      m_skyCBCopy.m_uvTimeScale.y, 0.0f, 1.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.Horizon.High",    m_skyCBCopy.m_horizonHigh, 0.0f, 1.0f);
        RegisterRangedFloat ("Landscape.Sky.Cloud.Horizon.Low",     m_skyCBCopy.m_horizonLow,  0.5f, 1.0f);
#endif
    }
#endif

#ifdef USE_SUN
    {
        // material
        GenericMaterialSetup matSetup;
        matSetup.m_name = "Sun";

        GenericMaterialTextureSetup texSetup(GenericMaterialSlotID_Diffuse0);
        texSetup.Init(sunFilename);

        matSetup.SetTexture(ShaderType_Frag, texSetup);
        matSetup.m_genericFrag.m_matDiffuseColour = glm::vec4(m_sunLuma, m_sunLuma, m_sunLuma, 1.0f);

        // state and object
        RasteriserStateSetup rsSetup;
        DepthStencilStateSetup dsSetup;
        BlendStateSetup bsSetup;

        std::vector<std::string> sunDefines;
        sunDefines.push_back("DIFFUSE_COLOUR");

        m_sun = new UnitSphere(device, rsSetup, dsSetup, bsSetup, 32, 32, false, true, true, &matSetup, &sunDefines);
    }
#endif

    // components
#ifdef USE_TERRAIN
    m_terrain = new Terrain(device, config);
#endif
//#ifdef USE_WATER
//    m_waterGraphNode = new Water(device, seaMask);
//    waterPass->SetWater(m_waterGraphNode);
//#endif
    m_waterGraphNode = waterPass;
    m_godRaysGraphNode = godRaysPass;

    // override sea level
    #ifdef USE_TERRAIN
    if (m_waterGraphNode)
    {
        float seaLevel = m_waterGraphNode->GetSeaLevel();
        m_terrain->OverrideSeaLevel(seaLevel);
        m_waterGraphNode->SetSeaLevel(seaLevel);
    }
    #endif

    // tweakables
    RegisterRangedFloat("Landscape.XZScale", m_scale, 0.5f, 50.0f);
    RegisterRangedFloat("Landscape.YScale", m_heightScale, 0.1f, 4.0f);

    RegisterRangedFloat("Landscape.Sun.Distance", m_sunDistance, 0, 100.0f);
    RegisterRangedFloat("Landscape.Sun.HeightBodge (if 0, uses actual sun height)", m_sunHeightBodge, 0, 50.0f);
    RegisterRangedFloat("Landscape.Sun.Scale", m_sunScale, 0, 4.0f);
    RegisterRangedFloat("Landscape.Sun.Luminance", m_sunLuma, 0, 50);

    RegisterRangedFloat("Shadows.LandscapeFarZClamp", gFarZClamp, 0, 20);
}

LandscapeSceneObject::~LandscapeSceneObject()
{
#ifdef USE_SUN
    delete m_sun;
#endif

#ifdef USE_SKY
    delete m_sky;
    //delete m_skyDepthStencilState;
#endif

#ifdef USE_TERRAIN
    delete m_terrain;
#endif
//#ifdef USE_WATER
//    delete m_waterGraphNode;
//#endif
}

// since if we have a landscape, we have a ground plane
// this seems a reasonable place to attempt to try to calculate a far clip for the shadow camera
float LandscapeSceneObject::CalculateCameraFarClip(const Camera& sceneCamera, glm::vec3& hitPos)
{
    const glm::vec3 groundPlane(0, 0.5f, 0); // elevated slightly (TODO: probably this should use m_bounds, which implies a sequencing change)
    const glm::vec3 up(0, 1, 0);
    float maxDist = 0.0f;

    // all these are intended to improve the 'looking down' case.
    // looking accross is still awful as we don't yaw
#if 1
    // best so far: cast a ray along the centre of top face of the frustum and see if that hits 
    glm::matrix viewProj = glm::mul(sceneCamera.GetViewMatrix(), sceneCamera.GetProjMatrix());
    glm::matrix inverseViewProj = glm::inverse(viewProj);
    glm::vec4 viewTopRay = glm::vec4(0, 1, 1, 1); // x=centre y=top z=far
    glm::vec4 v4 = inverseViewProj * viewTopRay;
    glm::vec3 v3 = v4 / v4.w;

    float time;
    if (glm::intersectRayPlane(sceneCamera.GetEyePos(), v3, groundPlane, up, time))
    {
        glm::vec3 ray(v3 - sceneCamera.GetEyePos());
        float dist = glm::length(ray) * time;
        hitPos = sceneCamera.GetEyePos() + v3 * time;
        maxDist = std::min(dist, gFarZClamp);
    }
#elif 0
    // not as good:
    // use *all* the points on the far plane; can be better, but once top plane doesn't hit we get near plane hits which don't help
    Frustum::CalculatePointsParams frustumParams;
    frustumParams.useLegacy = false;

    Frustum::Points frustumPoints;
    Frustum::CalculatePoints(sceneCamera, frustumParams, frustumPoints);
    for (int i = 0; i < 4; i++)
    {
        const glm::vec3& pointNear = frustumPoints.points[i];
        const glm::vec3& pointFar = frustumPoints.points[i + 4] * 100000.0f;
        glm::vec3 dir = pointNear - pointFar;
        float castLength = glm::length(dir);

        float time;
        if (glm::intersectRayPlane(pointNear, pointFar, groundPlane, up, time))
        {
            float dist = time * castLength;

            if (dist > maxDist)
            {
                hitPos = pointNear + dir * time;
                maxDist = dist;
            }
        }
    }
    maxDist = std::min(maxDist, gFarZClamp);
#elif 0
    // worst (simplest) << best for CSM i suspect
    // use a hit point from a ray along the camera look vector
    const float lookScale = 20.0f;
    glm::vec3 lookDir = glm::normalize(sceneCamera.GetAtPos() - sceneCamera.GetEyePos());
    float time;
    if (glm::intersectRayPlane(sceneCamera.GetEyePos(), lookDir * lookScale, groundPlane, up, time))
    {
        maxDist = time * lookScale;
        hitPos = sceneCamera.GetEyePos() + (lookDir * maxDist);
    }
#else
    // make no attempt to restrict the far clip
#endif

    return maxDist;
}

void LandscapeSceneObject::Update(const float dt, const glm::vec3 &globalLightVector)
{
    float seaLevel = m_waterGraphNode ? GetSeaLevel() : 0;

    m_matrix = glm::scale(glm::vec3(m_scale, m_heightScale, m_scale)); // y is weird, surely this would be more useful as: m_scale * m_heightScale
#ifdef USE_WATER
    if (m_waterGraphNode && m_waterGraphNode->HasReflectPass())
        ReflectionView::Landscape_SetVars(seaLevel, m_matrix);
#endif

    float xzHalf = m_scale / 2.0f;
    float yHalf = m_heightScale / 2.0f;
    m_bounds.Set(
        glm::vec3(-xzHalf, -yHalf, -xzHalf),
        glm::vec3(+xzHalf, +yHalf, +xzHalf));

    m_terrain->LandscapeUpdate(seaLevel);
#ifdef USE_WATER
    if (m_waterGraphNode)
        m_waterGraphNode->LandscapeUpdate(Device::Get(), dt, m_matrix);
#endif

    glm::vec3 pos(globalLightVector);
    pos *= -m_sunDistance;

    if (m_sunHeightBodge)
        pos.y = m_sunHeightBodge; // interim hack

    m_sunPosition = pos;

#ifdef SKY_SHADER
    m_skyCBCopy.m_time += dt;
#endif
}

// note: this ignores worldMatrix
void LandscapeSceneObject::Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const
{
    bool isClippingPass = (Scene::GetSceneFlags() & SceneFlags_IsClippingPass) != 0;

    switch(sceneRenderPass)
    {
    case SceneRenderPass_SkyBox:
        RenderSky(device);
        break;

    case SceneRenderPass_Shadow:
    case SceneRenderPass_Opaque:
        RenderTerrain(device, isClippingPass);
        break;

    case SceneRenderPass_Transparent:
        // only render in main view
        if (isClippingPass == false) 
            RenderWater(device);
        break;

    default:
        assert(false);
        break;
    }
}

void LandscapeSceneObject::RenderSky(Device* device) const
{
    if (m_godRaysGraphNode) // null on ANDROID
        m_godRaysGraphNode->SetSunVars(m_sunPosition, m_sunScale);

    //device->PushDepthStencilState(m_skyDepthStencilState, 0);

#ifdef USE_SKY
    {
        ScopedDebugEvent marker(device, "Sky");

#ifdef SKY_SHADER
        Material* skyMaterial = m_sky->GetMaterial();
        size_t handle = device->GetMaterialUnformBufferHandle(skyMaterial, ShaderType_Frag, "cbData"); // clearly we could cache this
        SkyPixelCB* fcb = (SkyPixelCB*)device->MapMaterialUniformBuffer(skyMaterial, ShaderType_Frag, handle);
        memcpy(fcb, &m_skyCBCopy, sizeof(m_skyCBCopy));
        device->UnmapMaterialUniformBuffer(skyMaterial, ShaderType_Frag, handle);
#endif

        float scale = m_scale * m_skyScale;

        #ifdef DEBUG_SKY
            scale = 10.0f;
            glm::matrix matrix = glm::scale(glm::vec3(scale));
        #else
            glm::matrix matrix = glm::scale(glm::vec3(scale));
            //matrix *= DirectX::XMMatrixRotationX((float)M_PI / 2.0f);
            matrix = glm::mul(matrix, glm::translate(glm::vec3(0, -m_scale * 0.5f, 0)));
        #endif

        m_sky->Render(device, matrix);
    }
#endif

#ifdef USE_SUN
    {
        ScopedDebugEvent marker(device, "Sun");

        glm::matrix matrix = glm::scale(glm::vec3(m_sunScale));
        matrix = glm::mul(matrix, glm::translate(m_sunPosition));
        m_sun->Render(device, matrix);
    }

    //device->PopDepthStencilState();
#endif
}

void LandscapeSceneObject::RenderTerrain(Device* device, bool seaClip) const
{
#ifdef USE_TERRAIN
    m_terrain->Render(device, m_matrix, seaClip);
#endif
}

void LandscapeSceneObject::RenderWater(Device* device) const
{
// water is now rendered via pass system
//#ifdef USE_WATER
//    m_waterGraphNode->Render(device, m_matrix, device->GetTransparentPassTarget());
//#endif
}

float LandscapeSceneObject::GetSeaLevel() const
{
#ifdef USE_WATER
    return m_waterGraphNode->GetSeaLevel();
#else
    return 0;
#endif
}