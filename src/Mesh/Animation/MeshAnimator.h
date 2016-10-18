#pragma once
#include "stdafx.h"

struct Skeleton;
struct Bone;
class Animation;
class AnimationChannel;

class MeshAnimator
{
public:
    static MeshAnimator* CreateMeshAnimator(Skeleton* skeleton, const struct aiScene* srcScene);

    void Update(float dt);

private:
    MeshAnimator(Skeleton* skeleton, const struct aiScene* srcScene);
    Animation* ProcessAnimation(const struct aiAnimation* aiAnim);
    AnimationChannel* ProcessAnimationChannel(const struct aiNodeAnim* aiChannel, Bone* foundBone, float duration, float timeScale);

    Skeleton* m_skeleton;
    std::vector<Animation*> m_animations;

    Animation* m_activeAnim;
    float m_time;
};
