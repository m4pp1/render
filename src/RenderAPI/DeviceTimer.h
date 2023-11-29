#pragma once
#include "stdafx.h"
#include "Device.h"
#include "System/Timer.h"

// possibly PassTiming could move here
struct FrameStats
{
    FrameStats()
    {
    }

    float Total() const
    {
        return osTime + engineTime + acquireTime + presentTime;
    }

    float osTime = 0;
    float engineTime = 0;
    float acquireTime = 0;
    float presentTime = 0;

    float fillTilesTime = 0;
    float gatherTime = 0;

    int numVerticesDrawn = 0;

    int cullDrawn = 0;
    int cullTotal = 0;
};

class FrameStatsHelper
{
public:
    static FrameStatsHelper& Get();

    void Init()
    {
        m_deltaTime.Update();
        m_interFrameTimer.Update();
    }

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

    void SetNumVerticesDrawn(int numVerticesDrawn)
    {
        m_thisFrameStats.numVerticesDrawn = numVerticesDrawn;
    }

    void AddCullResults(int cullDrawn, int cullTotal)
    {
        m_thisFrameStats.cullDrawn += cullDrawn;
        m_thisFrameStats.cullTotal += cullTotal;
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
