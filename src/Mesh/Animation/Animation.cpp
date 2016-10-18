#include "stdafx.h"
#include "Mesh/Animation/Animation.h"
#include "Mesh/Animation/AnimationChannel.h"

void Animation::SetTime(float time)
{
    assert(time >= 0 && time < m_duration);

    for (std::vector<AnimationChannel*>::iterator iter = m_channels.begin(); iter != m_channels.end(); ++iter)
    {
        (*iter)->UpdateBone(time, m_duration);
    }
}
