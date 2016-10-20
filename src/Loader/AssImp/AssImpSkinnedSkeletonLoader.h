#pragma once
#include "stdafx.h"

struct Skeleton;

struct BoneIndexWeightPair
{
    size_t  boneIndex;
    float   boneWeight;
};

typedef std::vector<BoneIndexWeightPair> PerVertexWeightData; // in practice, there are always <4. we could make this an array to reduce dynamic allocation
typedef std::vector<PerVertexWeightData> MeshWeightData;

Skeleton* AssImpLoadSkinnedSkeleton(const struct aiMesh* mesh, const struct aiScene* srcScene, const struct aiNode* meshNode, MeshWeightData& meshWeightData);
