#pragma once
#include "stdafx.h"

class Mesh;
class Material;

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, const struct aiMaterial* srcMaterial, Material* material, const struct aiScene* srcScene, const struct aiNode* meshNode);
