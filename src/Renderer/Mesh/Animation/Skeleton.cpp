#include "stdafx.h"
#include "Renderer/Mesh/Animation/Skeleton.h"

const unsigned int SkeletonBoneDebugFlags =
    SkeletonBone::DebugRenderFlag_Locators |
    SkeletonBone::DebugRenderFlag_BoneNames |
    SkeletonBone::DebugRenderFlag_Lines |
    0;

Skeleton::Skeleton()
    :   m_root(NULL)
{
}

void Skeleton::DebugRender(const std::vector<glm::matrix>& flatBoneLocalMatrix, const glm::matrix& matrix, const float scale) const
{
    if (SkeletonBoneDebugFlags)
        m_root->DebugRender(flatBoneLocalMatrix, matrix, SkeletonBoneDebugFlags, scale);
}
