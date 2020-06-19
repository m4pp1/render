#pragma once
#include "stdafx.h"

template<size_t SmoothFrames>
struct Smooth
{
    void Reset()
    {
        m_history.reserve(SmoothFrames);
        m_history.clear();
    }

    void Update(const float dt)
    {
        if (m_history.size() == SmoothFrames)
            m_history.erase(m_history.begin());
        m_history.push_back(dt);
    }

    float Get() const
    {
        float dt = 0;

        for (size_t i = 0; i < m_history.size(); ++i)
            dt += m_history[i];

        dt /= m_history.size();

        return dt;
    }

    std::vector<float> m_history;
};
