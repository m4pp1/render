#include "stdafx.h"
#include "Renderer/Mesh/Animation/Animation.h"
#include "Renderer/Mesh/Animation/AnimationChannel.h"
#include "Renderer/Mesh/Animation/SkeletonBone.h"

Animation::Animation(float duration)
    :   m_duration(duration)
{
}

void Animation::UpdateBonesForTime(std::vector<DirectX::XMMATRIX>& flatLocalBoneMatrix, float time) const
{
    assert(time >= 0 && time < m_duration);

    for (std::vector<const AnimationChannel*>::const_iterator iter = m_channels.begin(); iter != m_channels.end(); ++iter)
    {
        const AnimationChannel* channel = *iter;
        const SkeletonBone* bone = channel->GetBone();
        size_t boneIndex = bone->GetBoneIndex();
        DirectX::XMMATRIX& boneMatrix = flatLocalBoneMatrix[boneIndex];

        channel->SetBoneMatrixForTime(boneMatrix, time, m_duration);
    }
}
