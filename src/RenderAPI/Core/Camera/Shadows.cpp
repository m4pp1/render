#include "stdafx.h"
#include "RenderAPI/Core/Camera/Shadows.h"

// tbh this could be in the header, this cpp is kinda redundant
const ShadowFameData::CascadeData* ShadowFameData::GetCascadeData(int lightIndex) const
{
    if (m_lightData.m_lightIndex == lightIndex)
        return m_lightData.m_cascades;

    return nullptr;
}
