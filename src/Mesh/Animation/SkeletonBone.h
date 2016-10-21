#pragma once
#include "stdafx.h"

class SkeletonBone : public AlignedAllocationPolicy<16>
{
public:
    SkeletonBone(const std::string& name, const DirectX::XMMATRIX& localMatrix, const DirectX::XMMATRIX& inverseBindMatrix);

    void AddChild(SkeletonBone* child) { m_children.push_back(child); }

    typedef std::vector<SkeletonBone*> BoneVector;
    const BoneVector& GetChildren() const { return m_children; }

    static const size_t InvalidBoneIndex = -1;
    size_t GetBoneIndex() const { return m_boneIndex; }
    void SetBoneIndex(size_t boneIndex) { m_boneIndex = boneIndex; }

    void InitialPopulateFlatBoneLocalMatrixArray(std::vector<DirectX::XMMATRIX>& flatBoneLocalMatrix) const;

    const DirectX::XMMATRIX& GetInverseBindMatrix() const { return m_inverseBindMatrix; }

    static const unsigned int DebugRenderFlag_Locators = 1;
    static const unsigned int DebugRenderFlag_BoneNames = 2;
    static const unsigned int DebugRenderFlag_Lines = 4;

    void DebugRender(const std::vector<DirectX::XMMATRIX>& flatBoneLocalMatrix, const DirectX::XMMATRIX& parentMatrix, const unsigned int flags) const;
    SkeletonBone* FindChildBone(const std::string& findName);

private:
    std::string         m_name;
    size_t              m_boneIndex;

    const DirectX::XMMATRIX m_localMatrix; // only ever set at startup, we keep this for non-animated bones which need InitialPopulate
    const DirectX::XMMATRIX m_inverseBindMatrix;

    std::vector<SkeletonBone*>  m_children;
};
