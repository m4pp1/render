#pragma once
#include "stdafx.h"
#include "Renderer/Mesh/Animation/SkeletonBone.h"

class Skeleton
{
public:
    Skeleton();

    void SetRoot(SkeletonBone* root) { m_root = root; }
    SkeletonBone* GetRoot() const { return m_root; }
    
    size_t AddBoneToFlatArray(SkeletonBone* bone)
    {
        size_t dstBoneIndex = m_flatBonesArray.size();
        m_flatBonesArray.push_back(bone);

        return dstBoneIndex;
    }

    void InitialPopulateFlatBoneLocalMatrixArray(std::vector<glm::matrix>& flatBoneLocalMatrix) const
    {
        m_root->InitialPopulateFlatBoneLocalMatrixArray(flatBoneLocalMatrix);
    }

    typedef std::vector<SkeletonBone*> BoneVector;
    const BoneVector& GetFlatBonesArray() const { return m_flatBonesArray; }

    void DebugRender(const std::vector<glm::matrix>& flatBoneLocalMatrix, const glm::matrix& matrix, const float scale) const;
    SkeletonBone* FindBone(const std::string& name) { return m_root->FindChildBone(name); }

private:
    SkeletonBone*               m_root;
    std::vector<SkeletonBone*>  m_flatBonesArray;
};
