#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Camera/Shadows.h"

void SetupLightCamera(const Camera& sceneCamera, const Light& light, const int cascade, ShadowConstants& shadowConstants, DebugQueue* debugQueue, Camera& outLightCamera);
