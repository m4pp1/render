#include "stdafx.h"
#include "Renderer/Mesh/Animation/AnimationChannel.h"
#include "Renderer/Mesh/Animation/Skeleton.h"

AnimationChannel::AnimationChannel(SkeletonBone* bone, const PosKeys* posKeys, const RotKeys* rotKeys, const ScaleKeys* scaleKeys)
    :   m_bone(bone)
    ,   m_posKeys(posKeys)
    ,   m_rotKeys(rotKeys)
    ,   m_scaleKeys(scaleKeys)
{
}
AnimationChannel::~AnimationChannel()
{
    delete m_posKeys;
    delete m_rotKeys;
    delete m_scaleKeys;
}

DirectX::XMVECTOR VectorInterpolator(const DirectX::XMVECTOR from, const DirectX::XMVECTOR to, float lerp)
{
    return DirectX::XMVectorLerp(from, to, lerp);
}

DirectX::XMVECTOR QuatInterpolator(const DirectX::XMVECTOR from, const DirectX::XMVECTOR to, float lerp)
{
    return DirectX::XMQuaternionSlerp(from, to, lerp);
}

void AnimationChannel::SetBoneMatrixForTime(DirectX::XMMATRIX& boneMatrix, float time, float totalTime) const
{
    DirectX::XMVECTOR pos = m_posKeys->GetValue(time, VectorInterpolator);
    DirectX::XMVECTOR rot = m_rotKeys->GetValue(time, QuatInterpolator);
    DirectX::XMVECTOR sca = m_scaleKeys->GetValue(time, VectorInterpolator);

    // TODO: this could definitely be more efficient
    DirectX::XMMATRIX posMatrix = DirectX::XMMatrixTranslationFromVector(pos);
    DirectX::XMMATRIX rotMatrix = DirectX::XMMatrixTranspose(DirectX::XMMatrixRotationQuaternion(rot));
    DirectX::XMMATRIX scaMatrix = DirectX::XMMatrixScalingFromVector(sca);

    //  NOTE: this is the order AssImp data requires
    boneMatrix = scaMatrix * rotMatrix * posMatrix;
}

