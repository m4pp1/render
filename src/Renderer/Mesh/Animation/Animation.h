#pragma once
#include "stdafx.h"
#include "Renderer/Mesh/Animation/AnimationChannel.h"

class AnimationChannel;

class Animation
{
public:
    Animation(float duration);

    void AddChannel(const AnimationChannel* channel) { m_channels.push_back(channel); }
    const float GetDuration() const { return m_duration; }

    void UpdateBonesForTime(std::vector<DirectX::XMMATRIX>& flatLocalBoneMatrix, float time) const;

private:
    std::vector<const AnimationChannel*> m_channels;
    float m_duration;
};
