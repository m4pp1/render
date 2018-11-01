#include "stdafx.h"
#include "Device.h"
#include "Camera/Camera.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "Texture/TextureManager.h"
#include "Texture/TextureSetup.h"
#include "Texture/Texture.h"
#include "State/BlendState.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Line.h"
#include "DebugUtil/Sphere.h"
#include "DebugUtil/Options/DebugOptions.h"
#include "DeviceOptions.h"
#include "Resources/Resources.h"
#include "Light/Light.h"
#include "Mesh/Mesh.h"
#include "Mesh/UnitSphere.h"
#include "Feature/FullScreenEffect.h"
#include "Feature/DeferredLighting.h"
#include "Feature/PostProcess/PostProcessStack.h"
#include "Feature/PostProcess/AntiAlias.h"
#include "Feature/PostProcess/Bloom.h"
#include "Feature/PostProcess/ChromaticShift.h"
#include "Feature/PostProcess/ToonShading.h"
#include "Feature/PostProcess/ToonOutline.h"
#include "Feature/PostProcess/ToneMap.h"
#include "Feature/PostProcess/SSAO.h"
#include "Feature/PostProcess/GodRays.h"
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