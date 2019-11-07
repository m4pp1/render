#pragma once
#include "Renderer/Loader/W2Mesh/W2MeshCommon.h"

class Material;
struct GenericMaterialSetup;

void ProcessMesh(const LoadContext& ctx, const ContentChunkHeader& chunk, const std::vector<GenericMaterialSetup>& materials);
