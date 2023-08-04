#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/DeviceOptions.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "RenderAPI/DeviceTimer.h"
#include "System/FileSystem.h"
#include "System/Log.h"
#include "System/Input.h" // dubious
#include "Maths/MiscGLM.h"

#define USE_PIPELINE_CACHE

#ifdef VULKAN
    #define USE_PRE_ROTATE_MATRIX
#endif

Device* Device::sm_device = NULL;
PipelineStateVariantStack g_globalPipelineVariantStack; // clunky dependency workaround

glm::vec4 Device::s_clearColour(0, 0.2f, 0.4f, 1.0f);

const float Device::s_specPowerRangeMin = 0.1f;
const float Device::s_specPowerRangeMax = 1000.0f;

#ifdef USE_PRE_ROTATE_MATRIX
glm::matrix g_preRotateMatrix;
#endif

//
//
//

FrameStatsHelper g_frameStatsHelper;

FrameStatsHelper& FrameStatsHelper::Get()
{
    return g_frameStatsHelper;
}

//
//
//

void Device::InitCommon()
{
    m_debugMarkers.reserve(4096);

    m_shadowCallback = nullptr;
    m_materialManager = new MaterialManager(this);
    m_textureManager = new TextureManager;
    m_currentPassWireframe = false;
    m_resourcesWrapper->Init();

#ifdef USE_PRE_ROTATE_MATRIX
    g_preRotateMatrix = glm::identity_matrix();
#endif
}

void Device::DoneCommon()
{
    m_resourcesWrapper->Done();
    delete m_textureManager;
    delete m_materialManager;
}

//
//
//

void Device::SetDownscale(const int downscale)
{
#ifdef DEVICE_USE_DOWNSCALE
    m_downscale = downscale;
#endif
}

//
//
//

void Device::RegisterInitable(DeviceInitable* initable)
{
    m_initables.push_back(initable);
    initable->Init(this);
}

void Device::UnregisterInitable(DeviceInitable* initable)
{
    std::vector<DeviceInitable*>::iterator iter = std::find(m_initables.begin(), m_initables.end(), initable);
    assert(iter != m_initables.end());
    m_initables.erase(iter);

    initable->Done(this);
}


//
//
//

void Device::PushPipelineStateVariant(const PipelineStateVariant& variant)
{
    g_globalPipelineVariantStack.Push(variant);
}

void Device::PopPipelineStateVariant()
{
    g_globalPipelineVariantStack.Pop();
}

//
//
//

ShaderCode* Device::Compile(const ShaderCodeSetup& setup, const LightingConfig* overrideLightingConfig, bool assertOnError, bool optimise)
{
    const LightingConfig& lightingConfig = overrideLightingConfig ? *overrideLightingConfig : m_lightingConfig;
    ShaderDefineVector engineDefines;

    if (setup.HasDefine("LIGHTING"))
    {
        for (unsigned int i = 0, mask = 1; i < lightingConfig.m_numLights; ++i, mask <<= 1)
        {
            std::string define;
            define.append("APPLY_LIGHT_");

            if (lightingConfig.m_lightFlagsPoint & mask)
                define.append("POS_");
            else
                define.append("DIR_");

            char index[2];
            index[0] = '0' + i;
            index[1] = 0;
            assert(index[0] <= '9');
            define.append(index);

            AddShaderDefineToVector(engineDefines, define, "1");
        }
    }
    // else we'll assume it's something to be done after lighting (eg. debug rendering)

    return InternalCompile(setup, engineDefines, assertOnError, optimise);
}

//
//
//

void Device::SetGlobalLights(const glm::vec3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig, const bool setScissorRect)
{
    const bool useDebugs = 1;

    if (lightingConfig == NULL)
        lightingConfig = &m_lightingConfig;

    assert(numLights == lightingConfig->m_numLights); // TODO: ultimately we could fill remainder (currently only done in Scene::SetSceneLights)

    ScissorRect fullViewportRect;
    GetViewportRect(fullViewportRect);

    ScissorRect scissorRect;
    {
        const ShadowAttachData* shadowAttachData = nullptr;
        const ShadowFameData* shadowFrameData = nullptr;

        if (m_shadowCallback)
        {
            shadowAttachData = m_shadowCallback->GetAttachData();
            shadowFrameData = m_shadowCallback->GetFrameData();
        }

        LightingPixelConstantBuffer cb;
        Camera* sceneCamera = GetCamera();

        cb.m_ambient = /*SRGBiseColour*/(ambient);
        cb.m_debugInt = 0;

        if (Input::Held('C'))
            cb.m_debugInt = 1;

        for (unsigned int i = 0, mask = 1; i < lightingConfig->m_numLights; ++i, mask <<= 1)
        {
            const Light& srcLight = lights[i];
            DeviceLight& dstLight = cb.m_lights[i];

            assert(srcLight.m_isPoint == ((lightingConfig->m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

            dstLight.Init(srcLight, sceneCamera, fullViewportRect, scissorRect);

            if (shadowFrameData)
            {
                const ShadowFameData::CascadeData* cascadeData = shadowFrameData->GetCascadeData(i);

                if (cascadeData)
                {
                    for (int cascade = 0; cascade < ShadowConstants::NumCascades; ++cascade)
                    {
                        // similar process to CameraVars::Set(), Device::BuildPerObjectData()
                        // potentially we could only do this if some property of the light indicated it was a shadow caster
                        dstLight.m_shadowMatrix[cascade] = glm::transpose(glm::mul(
                            cascadeData[cascade].m_view,
                            cascadeData[cascade].m_proj));
                    }
                }
            }
        }

        if (shadowFrameData)
        {
            const ShadowConstants::HLSL& globals = shadowFrameData->m_hlsl;

            cb.m_shadowGlobals = globals;
            cb.m_shadowGlobals.m_frozenViewMatrix = glm::transpose(globals.m_frozenViewMatrix);
        }

        SetLightingPixelConstantBuffer(cb, shadowAttachData);
    }

    if (setScissorRect)
    {
        assert(lightingConfig->m_numLights == 1);

        if (lightingConfig->m_lightFlagsPoint == 1)
            SetScissorRect(scissorRect);
        else
            SetScissorRect(fullViewportRect);
    }
}

//
//
//

void Device::BeginScenePass(const SceneRenderPass sceneRenderPass)
{
#ifdef _WINDOWS // GetAsyncKeyState() is not portable, but also my android device doesn't support wireframe
    m_currentPassWireframe = (GetAsyncKeyState('Z') != 0); // TODO: move to start of frame, or something

    if (m_currentPassWireframe)
    {
        PipelineStateVariant wireframe;
        wireframe.m_forceWireframe = true;

        // TODO: if SceneRenderPass_SkyBox, we need to clear but also retain the clear values we'd have had at startup
        // failing that, we need to comment out 'hasSkyBox = true;' in render.cpp
        PushPipelineStateVariant(wireframe);
    }
#else
    m_currentPassWireframe = false;
#endif
}

void Device::EndScenePass()
{
#ifdef _WINDOWS
    if (m_currentPassWireframe)
        PopPipelineStateVariant();
#endif
}

//
//
//

ScopedDebugEvent::ScopedDebugEvent(class Device* device, const char* text)
{
    #ifdef DEBUG_USE_EVENT_MARKERS
    m_device = device;
    m_device->PushDebugEvent(text);
    #endif
}

ScopedDebugEvent::~ScopedDebugEvent()
{
    #ifdef DEBUG_USE_EVENT_MARKERS
    m_device->PopDebugEvent();
    #endif
}

//
//
//

PipelineState* Device::CreatePipelineState(const ResourceName& resourceName, const PipelineStateSetup& pipelineStateSetup)
{
#ifdef USE_PIPELINE_CACHE
    uint32_t pipelineHash = pipelineStateSetup.Hash();

    //Log("Pipeline %s: %x\n", resourceName.m_text.c_str(), pipelineHash);
    //if (!strcmp(resourceName.m_text.c_str(), "tonemap-oneshot-last-lowest-pipe") ||
    //    !strcmp(resourceName.m_text.c_str(), "tonemap-reduce-0-pipe"))
    //{
    //    Log("break\n");
    //}

    TPipelineCache::iterator iter = m_pipelineCache.find(pipelineHash);
    if (iter != m_pipelineCache.end())
    {
        TCachedPipeline& cached = iter->second;
        cached.m_refCount++;
        return cached.m_state;
    }
#endif

    PipelineState* pipelineState = _CreatePipelineState(resourceName, pipelineStateSetup);

#ifdef USE_PIPELINE_CACHE
    TCachedPipeline cached;
    cached.m_state = pipelineState;
    m_pipelineCache[pipelineHash] = cached;
#endif

    return pipelineState;
}

void Device::DestroyPipelineState(PipelineState* pipelineState)
{
#ifdef USE_PIPELINE_CACHE
    for (TPipelineCache::iterator iter = m_pipelineCache.begin(); iter != m_pipelineCache.end(); ++iter)
    {
        TCachedPipeline& cached = iter->second;

        if (cached.m_state == pipelineState)
        {
            if (cached.m_refCount == 1)
            {
                // we are the only thing holding a pointer to the object, so delete it
                delete cached.m_state;

                // and remove it from the cache
                m_pipelineCache.erase(iter);
            }
            else
                cached.m_refCount--;

            return;
        }
    }
    assertm(false, "PipelineState not found in cache");
#else
    delete pipelineState;
#endif
}

//
//
//

void Device::SetPreRotateMatrix(const glm::matrix& matrix)
{
#ifdef USE_PRE_ROTATE_MATRIX
    g_preRotateMatrix = matrix;
#endif
}

glm::matrix Device::GetPreRotateMatrix() const
{
#ifdef USE_PRE_ROTATE_MATRIX
    return g_preRotateMatrix;
#else
    return glm::identity_matrix();
#endif
}

//
//
//

void CameraVars::Set(Camera* camera, const glm::vec3& cameraOffset)
{
    m_activeCamera = camera;;

    // jitter
#if 1
    m_jitter = glm::translate(cameraOffset);
#else
    m_jitter = glm::identity_matrix();
#endif

    // cache vars
    const glm::matrix& currView = camera->GetViewMatrix();
    const glm::matrix& lastView = camera->GetLastViewMatrix();
    glm::matrix currProj = camera->GetProjMatrix();
#ifdef USE_PRE_ROTATE_MATRIX
    currProj = glm::mul(currProj, g_preRotateMatrix);
#endif

    m_currView = currView;
    m_lastViewProj = glm::mul(glm::mul(lastView,currProj), m_jitter);
    m_currViewProj = glm::mul(glm::mul(currView,currProj), m_jitter);
}

// note: transpose was previously only used on Vulkan if USE_TRANSPOSED_MATRICES was defined
void Device::SetCamera(Camera* camera, glm::vec3 cameraOffset, const bool runInitables)
{
    CameraVars& vars = m_cameraVars;
    vars.Set(camera, cameraOffset);

    if (runInitables)
        for (DeviceInitable* initable : m_initables)
            initable->SetCamera(camera);

    // cache vars
    const glm::matrix& currView = camera->GetViewMatrix();
    glm::matrix currProj = camera->GetProjMatrix();
    const glm::matrix& jitter = vars.m_jitter;
#ifdef USE_PRE_ROTATE_MATRIX
    currProj = glm::mul(currProj, g_preRotateMatrix);
#endif

    // write cb
    PerViewConstantBuffer cb;

    cb.m_view = glm::transpose(currView);
    cb.m_proj = glm::transpose(glm::mul(currProj, jitter));

    cb.m_invView = glm::transpose(glm::inverse(currView));
    cb.m_invProj = glm::transpose(glm::inverse(glm::mul(currProj, jitter)));

    //calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https ://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    cb.m_depthPlanes.x = zFar / (zFar - zNear);
    cb.m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);
    cb.m_zNear = zNear;
    cb.m_zFar = zFar;

    cb.m_specPowerRange.x = Device::s_specPowerRangeMin;
    cb.m_specPowerRange.y = Device::s_specPowerRangeMax;

    // call platform code
    InternalSetCamera(camera, cb);
}

void Device::BuildPerObjectData(const glm::matrix& worldMatrix, PerObjectVertexConstantBuffer& data)
{
    CameraVars& vars = m_cameraVars;

    // quite a few assumptions in m_prevWorldViewProjection
    // - model matrix hasn't changed (this is goint to be annoying)
    // - skinning matrices haven't changed (eek!)
    // - proj matrix has't changed

    data.m_world = glm::transpose(worldMatrix);
    data.m_worldView = glm::transpose(glm::mul(worldMatrix, (glm::matrix&)vars.m_currView));
    data.m_worldViewProjection = glm::transpose(glm::mul(worldMatrix, (glm::matrix&)vars.m_currViewProj));
    data.m_prevWorldViewProjection = glm::transpose(glm::mul(worldMatrix, (glm::matrix&)vars.m_lastViewProj));
}

// note: don't use the scene camera, use the supplied camera
glm::matrix Device::BuildWorldViewProjectionMatrix(const glm::matrix& worldMatrix, Camera* camera)
{
    CameraVars vars;
    vars.Set(camera, glm::vec3(0));

    return glm::transpose(glm::mul(worldMatrix, vars.m_currViewProj));
}
