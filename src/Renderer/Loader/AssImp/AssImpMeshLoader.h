#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class Mesh;
class Material;
class ResourceParams;

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const ResourceParams& params, const struct aiMaterial* srcMaterial, Material* material, const ShaderDefineVector& fragShaderDefines, const struct aiScene* srcScene, const struct aiNode* meshNode);
