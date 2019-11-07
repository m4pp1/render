#pragma once
#include "stdafx.h"
#include "W2MeshCommon.h"
#include "Renderer/Material/GenericMaterial.h"

struct GenericMaterialSetup;

bool ProcessMaterialInstance(const LoadContext& ctx, const ContentChunkHeader& chunk, const int materialIndex, GenericMaterialSetup& matSetup);
