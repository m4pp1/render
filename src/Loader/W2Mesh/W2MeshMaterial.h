#pragma once
#include "stdafx.h"
#include "W2MeshCommon.h"

class Material;

Material* ProcessMaterialInstance(const LoadContext& ctx, const ContentChunkHeader& chunk, int materialIndex);
