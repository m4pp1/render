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
#if 0 // i don't have a good generic solution for the scaling problems; anything is better than nothing. values for dragon.sample
    float boneLocatorScale = 0.1f;
    float textScale = boneLocatorScale * 0.1f;
#else
    float boneLocatorScale = 1.0f;
    float textScale = 1.0f;
#endif

    const glm::matrix& boneLocalMatrix = flatBoneLocalMatrix[m_boneIndex];
    glm::matrix boneWorldMatrix = glm::mul(boneLocalMatrix, parentMatrix);
    const glm::vec3& boneWorldPos = (const glm::vec3&)boneWorldMatrix[3];

    if (flags & DebugRenderFlag_Locators)
    {
        glm::matrix scaleMatrix = glm::scale(glm::vec3(boneLocatorScale));
        scaleMatrix = glm::mul(scaleMatrix, boneWorldMatrix);

        DebugLocator::Queue(scaleMatrix);
    }

    if (flags & DebugRenderFlag_BoneNames)
        DebugText::Queue3D(m_name.c_str(), boneWorldPos, glm::vec4(1, 1, 0, 1), textScale);

    if (flags & DebugRenderFlag_Lines)
        DebugLine::Queue3D((const glm::vec3&)parentMatrix[3], boneWorldPos);

    for (std::vector<SkeletonBone*>::const_iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->DebugRender(flatBoneLocalMatrix, boneWorldMatrix, flags);
    }
}
