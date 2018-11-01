#pragma once
#include "stdafx.h"

class Skeleton;
class Animation;

class AnimationSet
{
public:
    AnimationSet(Skeleton* skeleton);

    void AddAnimation(Animation* animation) { m_animations.push_back(animation); }

    const Skeleton* GetSkeleton() const { return m_skeleton; }

    const size_t GetNumAnimations() const { return m_animations.size(); }
    const Animation* GetAnimation(const size_t index) const { return m_animations[index]; }

private:
    Skeleton* m_skeleton;
    std::vector<Animation*> m_animations;
};
