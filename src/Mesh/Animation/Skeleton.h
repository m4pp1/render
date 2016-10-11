#pragma once
#include "stdafx.h"

struct Bone
{
    std::string         name;
    DirectX::XMMATRIX   matrix;
    std::vector<Bone*>  children;
};

struct Skeleton
{
    Bone*               root;
};

Skeleton* BuildSkeleton(const struct aiMesh* mesh, const struct aiScene* srcScene, const struct aiNode* meshNode);
