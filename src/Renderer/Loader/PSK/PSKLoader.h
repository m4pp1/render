#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Resources/ResourceParams.h"

class SceneObject;

void ImportPSK(const char* filename, const ResourceParams& params, SceneObject* attachObject);
