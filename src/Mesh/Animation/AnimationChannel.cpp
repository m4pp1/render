#include "stdafx.h"
#include "Mesh/Animation/AnimationChannel.h"
#include "Mesh/Animation/Skeleton.h"

DirectX::XMVECTOR VectorInterpolator(const DirectX::XMVECTOR from, const DirectX::XMVECTOR to, float lerp)
{
    return DirectX::XMVectorLerp(from, to, lerp);
}

DirectX::XMVECTOR QuatInterpolator(const DirectX::XMVECTOR from, const DirectX::XMVECTOR to, float lerp)
{
    return DirectX::XMQuaternionSlerp(from, to, lerp);
}

void AnimationChannel::UpdateBone(float time, float totalTime)
{
    DirectX::XMVECTOR pos = m_posKeys.GetValue(time, VectorInterpolator);
    DirectX::XMVECTOR rot = m_rotKeys.GetValue(time, QuatInterpolator);
    DirectX::XMVECTOR sca = m_scaleKeys.GetValue(time, VectorInterpolator);

#if 1 // this looks largely right tbh
    DirectX::XMMATRIX posMatrix = DirectX::XMMatrixTranslationFromVector(pos);
    DirectX::XMMATRIX rotMatrix = DirectX::XMMatrixTranspose(DirectX::XMMatrixRotationQuaternion(rot)); // transpose is a guess
    DirectX::XMMATRIX scaMatrix = DirectX::XMMatrixScalingFromVector(sca);

    //DirectX::XMMATRIX final = posMatrix * rotMatrix * scaMatrix;
    DirectX::XMMATRIX final = scaMatrix * rotMatrix * posMatrix;
    m_bone->matrix = final;
#else // seems a bit more like it should work. plus this is basically what AnimEvaluator.cpp seems to do
    DirectX::XMMATRIX rotMatrix = DirectX::XMMatrixRotationQuaternion(rot);

    for(unsigned int i = 0; i < 4; ++i)
        rotMatrix.r[i] = DirectX::XMVectorMultiply(rotMatrix.r[i], sca);

    rotMatrix.r[0] = DirectX::XMVectorSetW(rotMatrix.r[0], DirectX::XMVectorGetX(pos));
    rotMatrix.r[1] = DirectX::XMVectorSetW(rotMatrix.r[1], DirectX::XMVectorGetY(pos));
    rotMatrix.r[2] = DirectX::XMVectorSetW(rotMatrix.r[2], DirectX::XMVectorGetZ(pos));

    m_bone->matrix = DirectX::XMMatrixTranspose(rotMatrix);
#endif
}
