#pragma once
#include "stdafx.h"
#include "Renderer/Mesh/Animation/AnimationKeys.h"

class SkeletonBone;

typedef AnimationKeys<glm::vec3> PosKeys;
typedef AnimationKeys<glm::quat> RotKeys;
typedef AnimationKeys<glm::vec3> ScaleKeys;

class AnimationChannel
{
public:
    AnimationChannel(SkeletonBone* bone, const PosKeys* posKeys, const RotKeys* rotKeys, const ScaleKeys* scaleKeys);
    ~AnimationChannel();

    const SkeletonBone* GetBone() const { return m_bone; }

    void SetBoneMatrixForTime(glm::matrix& boneMatrix, float time, float totalTime) const;

private:
    SkeletonBone* m_bone;

    const PosKeys* m_posKeys;
    const RotKeys* m_rotKeys;
    const ScaleKeys* m_scaleKeys;
};
