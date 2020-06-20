#pragma once
#include "stdafx.h"
#include "Device.h"
#include "System/Timer.h"

// possibly PassTiming could move here
struct FrameStats
{
    FrameStats()
    {
        engineTime = acquireTime = presentTime = osTime = 0;
    }

    float Total() const
    {
        return osTime + engineTime + acquireTime + presentTime;
    }

    float osTime;
    float engineTime;
    float acquireTime;
    float presentTime;

    float fillTilesTime;
    float gatherTime;
};

class FrameStatsHelper
{
public:
    static FrameStatsHelper& Get();

    float BeginTick(FrameStats& lastFrameStats)
    {
        float dt = m_deltaTime.Update();
        lastFrameStats = m_thisFrameStats;
        m_thisFrameStats = FrameStats();
        return dt;
    }

    void SetFillTilesTime(float time)
    {
        m_thisFrameStats.fillTilesTime = time;
    }

    void SetGatherTime(float time)
    {
        m_thisFrameStats.gatherTime = time;
    }

    void SetAcquireTime(float acquireTime)
    {
        m_thisFrameStats.acquireTime = acquireTime;
    }

    void SetPresentTime(float presentTime)
    {
        m_thisFrameStats.presentTime = presentTime;
    }

    void EndTick(float tickTime)
    {
        m_interFrameTime = m_interFrameTimer.Update();
        m_thisFrameStats.osTime = m_interFrameTime - tickTime;
        m_thisFrameStats.engineTime = tickTime - (m_thisFrameStats.acquireTime + m_thisFrameStats.presentTime);
    }

private:
    Timer	    m_interFrameTimer;
    Timer       m_deltaTime;
    FrameStats  m_thisFrameStats;
    float       m_interFrameTime;
};
