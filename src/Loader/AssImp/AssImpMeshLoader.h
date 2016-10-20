#pragma once
#include "stdafx.h"

class Mesh;
class Material;

Mesh* AssImpLoadMesh(const struct aiMesh* mesh, Material* material, const struct aiScene* srcScene, const struct aiNode* meshNode);
