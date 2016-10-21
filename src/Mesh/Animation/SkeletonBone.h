#pragma once
#include "stdafx.h"

class SkeletonBone : public AlignedAllocationPolicy<16>
{
public:
    SkeletonBone(const std::string& name, const DirectX::XMMATRIX& localMatrix);

    void AddChild(SkeletonBone* child) { m_children.push_back(child); }

    typedef std::vector<SkeletonBone*> BoneVector;
    const BoneVector& GetChildren() const { return m_children; }

    static const size_t InvalidBoneIndex = -1;
    size_t GetBoneIndex() const { return m_boneIndex; }
    void SetBoneIndex(size_t boneIndex) { m_boneIndex = boneIndex; }

    void SetLocalMatrix(const DirectX::XMMATRIX& localMatrix) { m_localMatrix = localMatrix; }
    const DirectX::XMMATRIX& GetLocalMatrix() const { return m_localMatrix; }

    void SetInverseBindMatrix(const DirectX::XMMATRIX& inverseBindMatrix) { m_inverseBindMatrix = inverseBindMatrix; }
    const DirectX::XMMATRIX& GetInverseBindMatrix() const { return m_inverseBindMatrix; }

    static const unsigned int DebugRenderFlag_Locators = 1;
    static const unsigned int DebugRenderFlag_BoneNames = 2;
    static const unsigned int DebugRenderFlag_Lines = 4;

    void DebugRender(const DirectX::XMMATRIX& parentMatrix, const unsigned int flags);
    SkeletonBone* FindChildBone(const std::string& findName);

private:
    std::string         m_name;
    size_t              m_boneIndex;

    DirectX::XMMATRIX   m_localMatrix;
    DirectX::XMMATRIX   m_inverseBindMatrix;

    std::vector<SkeletonBone*>  m_children;
};
