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
    static MeshAnimator* CreateMeshAnimator(Skeleton* skeleton, const struct aiScene* srcScene);
    ~MeshAnimator();

    void Update(float dt);
    void PreRender(Device* device);

private:
    MeshAnimator(Skeleton* skeleton, const struct aiScene* srcScene);
    Animation* ProcessAnimation(const struct aiAnimation* aiAnim);
    AnimationChannel* ProcessAnimationChannel(const struct aiNodeAnim* aiChannel, SkeletonBone* foundBone, float duration, float timeScale);

    Skeleton* m_skeleton;
    std::vector<Animation*> m_animations;

    Animation* m_activeAnim;
    float m_time;

    ConstantBuffer* m_constantBuffer;
};
