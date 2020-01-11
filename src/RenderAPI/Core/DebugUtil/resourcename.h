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

    void append(const char* suffix)
    {
        m_text.append(suffix);
    }
    const char* NameOrNull() const { return m_text.c_str(); }
    std::string NameOrEmpty() const { return m_text; }
    std::string m_text;
    #else
    ResourceName(const std::string text) {}
    void append(const char* text) {}
    const char* NameOrNull() const { return nullptr; }
    std::string NameOrEmpty() const { return std::string(); }
    #endif
};
