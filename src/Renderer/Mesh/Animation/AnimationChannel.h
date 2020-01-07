#pragma once
#include "stdafx.h"
#include "Renderer/Mesh/Animation/AnimationKeys.h"

class SkeletonBone;

typedef AnimationKeys<DirectX::XMVECTOR> PosKeys;
typedef AnimationKeys<DirectX::XMVECTOR> RotKeys;
typedef AnimationKeys<DirectX::XMVECTOR> ScaleKeys;

class AnimationChannel
{
public:
    AnimationChannel(SkeletonBone* bone, const PosKeys* posKeys, const RotKeys* rotKeys, const ScaleKeys* scaleKeys);
    ~AnimationChannel();

    const SkeletonBone* GetBone() const { return m_bone; }

    void SetBoneMatrixForTime(DirectX::XMMATRIX& boneMatrix, float time, float totalTime) const;

private:
    SkeletonBone* m_bone;

    const PosKeys* m_posKeys;
    const RotKeys* m_rotKeys;
    const ScaleKeys* m_scaleKeys;
};
