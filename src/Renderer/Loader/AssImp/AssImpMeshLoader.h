#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class Mesh;
class ResourceParams;
struct GenericMaterialSetup;

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const ResourceParams& params, const struct aiMaterial* srcMaterial, const GenericMaterialSetup& materialSetup, const struct aiScene* srcScene, const struct aiNode* meshNode);
