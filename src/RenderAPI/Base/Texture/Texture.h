#pragma once
#include "stdafx.h"

class Texture
{
public:
    friend class TextureManager;
    friend class VulkanTexture;

    virtual ~Texture() {}

    // nb. to simplify inheritance, all these types are directly inherited from Texture
    enum Type
    {
        Texture2D,
        CubeMap,
        RenderTarget,
        DepthBuffer,

        num_Type
    };

    const std::string& GetName() const { return m_name; }
    const Type& GetType() const { return m_type; }

    const UINT GetWidth() const { return m_width; }
    const UINT GetHeight() const { return m_height; }
    const UINT GetMipLevels() const { return m_mipLevels; }
    const bool HasSwizzle() const { return m_hasSwizzle; }

protected:
    Texture(const std::string& name, UINT width, UINT height, UINT mipLevels, Type type, bool hasSwizzle);

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    Type m_type;
    UINT m_width;
    UINT m_height;
    UINT m_mipLevels;
    bool m_hasSwizzle;
    ULONG m_refCount;
};