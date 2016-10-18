#pragma once
#include "stdafx.h"
#include "Mesh/Animation/AnimationKeys.h"

struct Bone;

typedef AnimationKeys<DirectX::XMVECTOR> PosKeys;
typedef AnimationKeys<DirectX::XMVECTOR> RotKeys;
typedef AnimationKeys<DirectX::XMVECTOR> ScaleKeys;

class AnimationChannel
{
public:
    void UpdateBone(float time, float totalTime);

    Bone* m_bone;

    PosKeys m_posKeys;
    RotKeys m_rotKeys;
    ScaleKeys m_scaleKeys;
};
