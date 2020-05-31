#include "stdafx.h"
#include "Renderer/Mesh/Animation/SkeletonBone.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "Maths/MiscGLM.h"

SkeletonBone::SkeletonBone(const std::string& name, size_t boneIndex, const glm::matrix& localMatrix, const glm::matrix& inverseBindMatrix)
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

void SkeletonBone::InitialPopulateFlatBoneLocalMatrixArray(std::vector<glm::matrix>& flatBoneLocalMatrix) const
{
    flatBoneLocalMatrix[m_boneIndex] = m_localMatrix;

    for (std::vector<SkeletonBone*>::const_iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->InitialPopulateFlatBoneLocalMatrixArray(flatBoneLocalMatrix);
    }
}

void SkeletonBone::DebugRender(const std::vector<glm::matrix>& flatBoneLocalMatrix, const glm::matrix& parentMatrix, const unsigned int flags) const
{
    const glm::matrix& boneLocalMatrix = flatBoneLocalMatrix[m_boneIndex];
    glm::matrix boneWorldMatrix = glm::mul(boneLocalMatrix, parentMatrix);

    if (flags & DebugRenderFlag_Locators)
        DebugLocator::Queue((DirectX::XMMATRIX&)boneWorldMatrix);

    if (flags & DebugRenderFlag_BoneNames)
        DebugText::Render3D(m_name.c_str(), (DirectX::XMVECTOR&)boneWorldMatrix[3], DirectX::XMFLOAT4(1, 1, 0, 1));

    if (flags & DebugRenderFlag_Lines)
        DebugLine::Queue3D((DirectX::XMVECTOR&)parentMatrix[3], (DirectX::XMVECTOR&)boneWorldMatrix[3]);

    for (std::vector<SkeletonBone*>::const_iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->DebugRender(flatBoneLocalMatrix, boneWorldMatrix, flags);
    }
}
