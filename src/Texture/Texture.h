#pragma once
#include "stdafx.h"

class Texture
{
public:
    friend class TextureManager;

    virtual ~Texture() {}

    const std::string& GetName() const { return m_name; }

    const UINT GetWidth() const { return m_width; }
    const UINT GetHeight() const { return m_height; }

protected:
    Texture(const std::string& name, UINT width, UINT height);

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    UINT m_width;
    UINT m_height;
    ULONG m_refCount;
};