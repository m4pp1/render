#pragma once
#include "stdafx.h"
#include "Mesh/Animation/Skinning.h"
#include "Mesh/Animation/SkeletonBone.h"

class Skeleton
{
public:
    Skeleton();

    void SetRoot(SkeletonBone* root) { m_root = root; }

    size_t AddBoneToFlatArray(SkeletonBone* bone)
    {
        size_t dstBoneIndex = m_flatBonesArray.size();
        m_flatBonesArray.push_back(bone);

        return dstBoneIndex;
    }

    typedef std::vector<SkeletonBone*> BoneVector;
    const BoneVector& GetFlatBonesArray() const { return m_flatBonesArray; }

    void BuildWorldMatrix() { m_root->BuildWorldMatrix(DirectX::XMMatrixIdentity()); }
    void Render(const DirectX::XMMATRIX& matrix) { m_root->Render(matrix); }
    SkeletonBone* FindBone(const std::string& name) { return m_root->FindChildBone(name); }

private:
    SkeletonBone*               m_root;
    std::vector<SkeletonBone*>  m_flatBonesArray;
};
