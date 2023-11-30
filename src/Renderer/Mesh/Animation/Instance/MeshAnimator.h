#pragma once
#include "stdafx.h"

class AnimationSet;
class Skeleton;
class SkeletonBone;
class Animation;
class Device;
class ConstantBuffer;
class StructuredBuffer;

class MeshAnimator
{
public:
    MeshAnimator(const Skeleton* skeleton, const AnimationSet* animationSet);
    ~MeshAnimator();

    void ImportAnimations(const AnimationSet* otherAnimationSet);
    void SetAnimation(const size_t index);
    const AnimationSet* GetAnimationSet() const { return m_animationSet; }

    void Update(float dt);

    void DebugRender(Device* device, const glm::matrix& matrix, const float scale);

    StructuredBuffer* GetBoneMatrices() { return m_boneMatrices; }

private:
    void BuildFlatBoneWorldMatrices(SkeletonBone* bone, const glm::matrix& parentMatrix);

private:
    const Skeleton* m_skeleton;

    AnimationSet* m_animationSet;
    const Animation* m_activeAnim;
    float m_time;

    StructuredBuffer* m_boneMatrices;
    std::vector<glm::matrix> m_flatBoneLocalMatrix;
    std::vector<glm::matrix> m_flatBoneWorldMatrix;
};
