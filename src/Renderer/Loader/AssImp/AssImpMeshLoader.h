#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class Mesh;
class ResourceParams;
struct MaterialSetup;

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const ResourceParams& params, const struct aiMaterial* srcMaterial, const MaterialSetup& materialSetup, const struct aiScene* srcScene, const struct aiNode* meshNode);
