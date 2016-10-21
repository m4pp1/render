#include "stdafx.h"
#include "Mesh/Animation/Skeleton.h"

const bool SkeletonBoneDebugFlags =
    //SkeletonBone::DebugRenderFlag_Locators |
    //SkeletonBone::DebugRenderFlag_BoneNames |
    //SkeletonBone::DebugRenderFlag_Lines |
    0;

Skeleton::Skeleton()
    :   m_root(NULL)
{
}

void Skeleton::DebugRender(const DirectX::XMMATRIX& matrix)
{
    if (SkeletonBoneDebugFlags)
        m_root->DebugRender(matrix, SkeletonBoneDebugFlags);
}
