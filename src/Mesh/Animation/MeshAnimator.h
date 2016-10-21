#pragma once
#include "stdafx.h"

class Skeleton;
class SkeletonBone;
class Animation;
class AnimationChannel;

class Device;
class ConstantBuffer;

class MeshAnimator
{
public:
    MeshAnimator(Skeleton* skeleton);
    ~MeshAnimator();

    void AddAnimation(Animation* animation) { m_animations.push_back(animation); }
    void SetAnimation(const size_t index) { assert(index < m_animations.size()); m_activeAnim = m_animations[index]; }

    void Update(float dt);
    void PreRender(Device* device);

private:
    void BuildFlatBoneWorldMatrices(std::vector<DirectX::XMMATRIX>& flatBoneWorldMatrix, SkeletonBone* bone, const DirectX::XMMATRIX& parentMatrix) const;

private:
    Skeleton* m_skeleton;
    std::vector<Animation*> m_animations;

    Animation* m_activeAnim;
    float m_time;

    ConstantBuffer* m_constantBuffer;
    std::vector<DirectX::XMMATRIX> m_flatBoneWorldMatrix;
};
