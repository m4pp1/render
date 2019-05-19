#pragma once
#include "stdafx.h"

// i'd like to ultimately have these perist, 
// but as a first pass we'll copy the bone matrices per-draw
//#define SKINNING_USE_CONSTANT_BUFFER

class AnimationSet;
class SkeletonBone;
class Animation;
class Device;
class ConstantBuffer;

class MeshAnimator
{
public:
    MeshAnimator(const AnimationSet* animationSet);
    ~MeshAnimator();

    void SetAnimation(const size_t index);
    const AnimationSet* GetAnimationSet() const { return m_animationSet; }

    void Update(float dt);

    void DebugRender(Device* device, const DirectX::XMMATRIX& matrix);
    void PreRender(Device* device);

private:
    void BuildFlatBoneWorldMatrices(SkeletonBone* bone, const DirectX::XMMATRIX& parentMatrix);

private:
    const AnimationSet* m_animationSet;

    const Animation* m_activeAnim;
    float m_time;

#ifdef SKINNING_USE_CONSTANT_BUFFER
    ConstantBuffer* m_constantBuffer;
#else
    std::vector<DirectX::XMMATRIX> m_transposedBoneMatrix;
#endif
    std::vector<DirectX::XMMATRIX> m_flatBoneLocalMatrix;
    std::vector<DirectX::XMMATRIX> m_flatBoneWorldMatrix;
};
