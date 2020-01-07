#include "stdafx.h"
#include "Renderer/Mesh/Animation/SkeletonBone.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLine.h"

SkeletonBone::SkeletonBone(const std::string& name, size_t boneIndex, const DirectX::XMMATRIX& localMatrix, const DirectX::XMMATRIX& inverseBindMatrix)
    : m_name(name)
    , m_boneIndex(boneIndex)
    , m_localMatrix(localMatrix)
    , m_inverseBindMatrix(inverseBindMatrix)
{
}

SkeletonBone* SkeletonBone::FindChildBone(const std::string& findName)
{
    if (m_name == findName)
        return this;

    for (std::vector<SkeletonBone*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        SkeletonBone* child = *iter;
        SkeletonBone* result = child->FindChildBone(findName);

        if (result)
            return result;
    }

    return NULL;
}

void SkeletonBone::InitialPopulateFlatBoneLocalMatrixArray(std::vector<DirectX::XMMATRIX>& flatBoneLocalMatrix) const
{
    flatBoneLocalMatrix[m_boneIndex] = m_localMatrix;

    for (std::vector<SkeletonBone*>::const_iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->InitialPopulateFlatBoneLocalMatrixArray(flatBoneLocalMatrix);
    }
}

void SkeletonBone::DebugRender(const std::vector<DirectX::XMMATRIX>& flatBoneLocalMatrix, const DirectX::XMMATRIX& parentMatrix, const unsigned int flags) const
{
    const DirectX::XMMATRIX& boneLocalMatrix = flatBoneLocalMatrix[m_boneIndex];
    DirectX::XMMATRIX boneWorldMatrix = boneLocalMatrix * parentMatrix;

    if (flags & DebugRenderFlag_Locators)
        DebugLocator::Queue(boneWorldMatrix);

    if (flags & DebugRenderFlag_BoneNames)
        DebugText::Render3D(m_name.c_str(), boneWorldMatrix.r[3], DirectX::XMFLOAT4(1, 1, 0, 1));

    if (flags & DebugRenderFlag_Lines)
        DebugLine::Queue3D(parentMatrix.r[3], boneWorldMatrix.r[3]);

    for (std::vector<SkeletonBone*>::const_iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->DebugRender(flatBoneLocalMatrix, boneWorldMatrix, flags);
    }
}
