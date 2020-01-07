#pragma once
#include "stdafx.h"

class AnimationSet;
class SkeletonBone;
class Animation;
class Device;
class ConstantBuffer;
class StructuredBuffer;

class MeshAnimator
{
public:
    MeshAnimator(const AnimationSet* animationSet);
    ~MeshAnimator();

    void SetAnimation(const size_t index);
    const AnimationSet* GetAnimationSet() const { return m_animationSet; }

    void Update(float dt);

    void DebugRender(Device* device, const DirectX::XMMATRIX& matrix);

    StructuredBuffer* GetBoneMatrices() { return m_boneMatrices; }

private:
    void BuildFlatBoneWorldMatrices(SkeletonBone* bone, const DirectX::XMMATRIX& parentMatrix);

private:
    const AnimationSet* m_animationSet;

    const Animation* m_activeAnim;
    float m_time;

    StructuredBuffer* m_boneMatrices;
    std::vector<DirectX::XMMATRIX> m_flatBoneLocalMatrix;
    std::vector<DirectX::XMMATRIX> m_flatBoneWorldMatrix;
};
