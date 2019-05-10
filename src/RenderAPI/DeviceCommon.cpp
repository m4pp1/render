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
#include "RenderAPI/Core/DebugUtil/Locators.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/DebugUtil/Line.h"
#include "RenderAPI/Core/DebugUtil/Sphere.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/DeviceOptions.h"
#include "RenderAPI/Core/Light/Light.h"
#include "Renderer/Resources/Resources.h" // DEP_TODO: 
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

void Device::PushPipelineStateVariant(const PipelineStateVariant& variant)
{
    gGlobalPipelineVariantStack.Push(variant);
}

void Device::PopPipelineStateVariant()
{
    gGlobalPipelineVariantStack.Pop();
}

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
