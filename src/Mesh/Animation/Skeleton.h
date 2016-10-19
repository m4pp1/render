#pragma once
#include "stdafx.h"
#include "Mesh/Animation/Skinning.h"

struct Bone // or SkeletonBone?
{
    void BuildWorldMatrix(const DirectX::XMMATRIX& parentMatrix);
    void Render(const DirectX::XMMATRIX& parentMatrix);
    Bone* FindBone(const std::string& findName);

    std::string         name;
    DirectX::XMMATRIX   inverseBindMatrix; // TODO: good name?

    DirectX::XMMATRIX   matrix;
    DirectX::XMMATRIX   globalMatrix; // TODO: probably shouldn't be here, this means we can't animate in parallel. is 'global' a good name, it means the whole hierarchy
    std::vector<Bone*>  children;
};

struct Skeleton
{
    void BuildWorldMatrix() { root->BuildWorldMatrix(DirectX::XMMatrixIdentity()); }
    void Render(const DirectX::XMMATRIX& matrix) { root->Render(matrix); }
    Bone* FindBone(const std::string& name) { return root->FindBone(name); }

    Bone*               root;
    std::vector<Bone*>  flatBonesArray;
};

Skeleton* BuildSkeleton(const struct aiMesh* mesh, const struct aiScene* srcScene, const struct aiNode* meshNode, MeshWeightData& meshWeightData); // TODO: probably this is a static func of Skeleton
