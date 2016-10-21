#pragma once
#include "stdafx.h"
#include "AnimationChannel.h"

class AnimationChannel;

class Animation
{
public:
    void UpdateBonesForTime(std::vector<DirectX::XMMATRIX>& flatLocalBoneMatrix, float time) const;

    std::vector<const AnimationChannel*> m_channels;
    float m_duration;
};
