#pragma once
#include "stdafx.h"

static const size_t MaxWeightsPerVertex = 4; // influnce limit

struct BoneIndexWeightPair
{
    size_t  boneIndex;
    float   boneWeight;
};

typedef std::vector<BoneIndexWeightPair> PerVertexWeightData; // in practice, there are always <4. we could make this an array to reduce dynamic allocation
typedef std::vector<PerVertexWeightData> MeshWeightData;
