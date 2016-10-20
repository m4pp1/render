#pragma once
#include "stdafx.h"

#if defined(_DEBUG)
    #define DEBUG_USE_OBJECT_NAMES
#endif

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