#pragma once
#include "stdafx.h"
#include "AnimationChannel.h"

class AnimationChannel;

class Animation
{
public:
    void SetTime(float time);

    std::vector<AnimationChannel*> m_channels;
    float m_duration;
};
