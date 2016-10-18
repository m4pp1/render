#pragma once
#include "stdafx.h"

struct Bone // or SkeletonBone?
{
    void Render(const DirectX::XMMATRIX& parentMatrix);
    Bone* FindBone(const std::string& findName);

    std::string         name;
    DirectX::XMMATRIX   matrix;
    std::vector<Bone*>  children;
};

struct Skeleton
{
    void Render(const DirectX::XMMATRIX& matrix) { root->Render(matrix); }
    Bone* FindBone(const std::string& name) { return root->FindBone(name); }

    Bone*               root;
};

Skeleton* BuildSkeleton(const struct aiMesh* mesh, const struct aiScene* srcScene, const struct aiNode* meshNode);
