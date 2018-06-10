#pragma once
#include "stdafx.h"

class Mesh;
class Material;
class ResourceParams;

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const ResourceParams& params, const struct aiMaterial* srcMaterial, Material* material, const struct aiScene* srcScene, const struct aiNode* meshNode);
