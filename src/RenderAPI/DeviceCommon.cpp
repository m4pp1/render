#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/DeviceOptions.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "Renderer/Scene/Resources/Resources.h" // DEP_TODO: 
#include "Renderer/Mesh/Mesh.h" // DEP_TODO: 
#include "Renderer/Mesh/UnitSphere.h" // DEP_TODO: 
#include "Renderer/Feature/FullScreenEffect.h"
#include "Renderer/Feature/DeferredLighting.h"
#include "Renderer/Feature/PostProcess/PostProcessStack.h"
#include "Renderer/Feature/PostProcess/AntiAlias.h"
#include "Renderer/Feature/PostProcess/Bloom.h"
#include "Renderer/Feature/PostProcess/ChromaticShift.h"
#include "Renderer/Feature/PostProcess/ToonShading.h"
#include "Renderer/Feature/PostProcess/ToonOutline.h"
#include "Renderer/Feature/PostProcess/ToneMap.h"
#include "Renderer/Feature/PostProcess/SSAO.h"
#include "Renderer/Feature/PostProcess/GodRays.h"
#include "System/FileSystem.h"

Device* Device::sm_device = NULL;
PipelineStateVariantStack gGlobalPipelineVariantStack; // clunky dependency workaround

float Device::s_clearColour[4] = { 0, 0.2f, 0.4f, 1.0f };

const float Device::s_specPowerRangeMin = 0.1f;
const float Device::s_specPowerRangeMax = 1000.0f;

//
//
//

void Device::InitCommon()
{
    m_materialManager = new MaterialManager(this);
    m_textureManager = new TextureManager;
    Resources::Init();
}

void Device::DoneCommon()
{
    Resources::Done();
    delete m_textureManager;
    delete m_materialManager;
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
    gGlobalPipelineVariantStack.Push(variant);
}

void Device::PopPipelineStateVariant()
{
    gGlobalPipelineVariantStack.Pop();
}

//
//
//

void Device::SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig, const bool setScissorRect)
{
    ConstantBuffer* lightingPixelConstantBuffer = m_lightingPixelConstantBuffer;
    const bool useDebugs = 1;

    if (lightingConfig == NULL)
        lightingConfig = &m_lightingConfig;
    else if (lightingConfig->m_customConstantBuffer)
        lightingPixelConstantBuffer = lightingConfig->m_customConstantBuffer;

    assert(numLights == lightingConfig->m_numLights); // TODO: ultimately we could fill remainder (currently only done in Scene::SetSceneLights)

    ScissorRect fullViewportRect;
    GetViewportRect(fullViewportRect);

    ScissorRect scissorRect;
    {
        LightingPixelConstantBuffer cb;
        Camera* camera = GetCamera();

        /* calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
        float zNear = camera->GetZNear();
        float zFar = camera->GetZFar();

        cb.m_depthPlanes.x = zFar / (zFar - zNear);
        cb.m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

        cb.m_specPowerRange.x = s_specPowerRangeMin;
        cb.m_specPowerRange.y = s_specPowerRangeMax;*/

        cb.m_ambient = /*SRGBiseColour*/(ambient);

        for (unsigned int i = 0, mask = 1; i < lightingConfig->m_numLights; ++i, mask <<= 1)
        {
            const Light& srcLight = lights[i];
            DeviceLight& dstLight = cb.m_lights[i];

            assert(srcLight.m_isPoint == ((lightingConfig->m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

            dstLight.Init(srcLight, camera, fullViewportRect, scissorRect);

            #ifdef LIGHT_RENDER_MARKERS
            DebugRenderLight(srcLight, camera);
            #endif
        }

        SetLightingPixelConstantBuffer(cb);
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

#if 0 // idk quite where this is going :O
void Device::DebugRenderLight(const Light& light, Camera* camera)
{
    // calculate world matrix for light
    DirectX::XMMATRIX worldMatrix;

    if (light.m_isPoint)
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*) & light.m_vector);
        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);

        if (light.m_debugRenderflags & Light::DebugRenderFlags_Radius)
            Sphere::Queue(pos, light.m_radius, true);
    }
    else
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*) & light.m_vector);
        pos = DirectX::XMVector3Normalize(pos);

        float scale = 30.0f;
        DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
        pos = DirectX::XMVector3TransformCoord(pos, scaleMatrix);

        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);

        // if it's a view space light
        if (light.m_worldSpaceDirectional == false)
        {
            // should probably consider making a getViewRotationMatrix available (and stored to avoid work)
            DirectX::XMMATRIX viewMatrixRotation = camera->GetViewMatrix();
            viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

            DirectX::XMMATRIX invViewMatrixRotation = DirectX::XMMatrixInverse(NULL, viewMatrixRotation);
            worldMatrix *= invViewMatrixRotation;
        }
    }

    // output using debug mechanisms
    if (light.m_debugRenderflags & Light::DebugRenderFlags_Locator)
        Locators::Queue(worldMatrix);

    #ifdef LIGHT_STORE_NAME
    if (light.m_debugRenderflags & Light::DebugRenderFlags_Name)
    {
        DirectX::XMFLOAT4 colour;
        colour.x = light.m_colour.x;
        colour.y = light.m_colour.y;
        colour.z = light.m_colour.z;
        colour.w = 1.0f;

        Text::Render3D(light.GetName(), worldMatrix.r[3], colour);
    }
    #endif
}
#endif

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
