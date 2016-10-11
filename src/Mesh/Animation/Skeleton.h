#pragma once
#include "stdafx.h"

struct Bone
{
    void Render(const DirectX::XMMATRIX& parentMatrix);

    std::string         name;
    DirectX::XMMATRIX   matrix;
    std::vector<Bone*>  children;
};

struct Skeleton
{
    void Render(const DirectX::XMMATRIX& matrix) { root->Render(matrix); }

    Bone*               root;
};

Skeleton* BuildSkeleton(const struct aiMesh* mesh, const struct aiScene* srcScene, const struct aiNode* meshNode);
