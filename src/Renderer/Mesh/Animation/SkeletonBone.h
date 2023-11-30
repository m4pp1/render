#pragma once
#include "stdafx.h"

class SkeletonBone : public AlignedClass
{
public:
    SkeletonBone(const std::string& name, size_t boneIndex, const glm::matrix& localMatrix, const glm::matrix& inverseBindMatrix);

    void AddChild(SkeletonBone* child) { m_children.push_back(child); }

    typedef std::vector<SkeletonBone*> BoneVector;
    const BoneVector& GetChildren() const { return m_children; }

    size_t GetBoneIndex() const { return m_boneIndex; }

    void InitialPopulateFlatBoneLocalMatrixArray(std::vector<glm::matrix>& flatBoneLocalMatrix) const;

    const glm::matrix& GetInverseBindMatrix() const { return m_inverseBindMatrix; }

    static const unsigned int DebugRenderFlag_Locators = 1;
    static const unsigned int DebugRenderFlag_BoneNames = 2;
    static const unsigned int DebugRenderFlag_Lines = 4;

    void DebugRender(const std::vector<glm::matrix>& flatBoneLocalMatrix, const glm::matrix& parentMatrix, const unsigned int flags, const float scale) const;
    SkeletonBone* FindChildBone(const std::string& findName);

private:
    std::string         m_name;
    size_t              m_boneIndex;

    const glm::matrix   m_localMatrix; // only ever set at startup, we keep this for non-animated bones which need InitialPopulate
    const glm::matrix   m_inverseBindMatrix;

    std::vector<SkeletonBone*>  m_children;
};
