#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"

class ResourceName
{
public:
    #ifdef DEBUG_USE_OBJECT_NAMES
    ResourceName(const std::string text)
    {
        m_text = text;
    }

    std::string m_text;
    #else
    ResourceName(const std::string text) {}
    #endif
};
