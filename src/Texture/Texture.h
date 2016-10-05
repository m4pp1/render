#pragma once
#include "stdafx.h"

class Texture
{
public:
    friend class TextureManager;
    friend class Device;

    const std::string& GetName() const { return m_name; }

protected:
    Texture(const std::string& name);

    void AddRef();
    ULONG Release();

private:
    const std::string& m_name;
    ULONG m_refCount;
};