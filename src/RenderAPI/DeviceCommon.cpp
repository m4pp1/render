#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Renderer/Material/MaterialManager.h" // DEP_TODO: 
#include "RenderAPI/Base/Material/Material.h"
#include "Renderer/Texture/TextureManager.h" // DEP_TODO: 
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Core/Debug/Locators.h"
#include "RenderAPI/Core/Debug/Text.h"
#include "RenderAPI/Core/Debug/Line.h"
#include "RenderAPI/Core/Debug/Sphere.h"
#include "RenderAPI/Core/Debug/Options/DebugOptions.h"
#include "RenderAPI/DeviceOptions.h"
#include "Renderer/Resources/Resources.h" // DEP_TODO: 
#include "RenderAPI/Core/Light/Light.h"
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