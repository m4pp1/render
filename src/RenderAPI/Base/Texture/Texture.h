#pragma once
#include "stdafx.h"

class Texture
{
public:
    friend class TextureManager;

    // nb. to simplify inheritance, all these types are directly inherited from Texture
    enum Type
    {
        Texture2D,
        CubeMap,
        RenderTarget,
        DepthBuffer,
        StagingRead,    // staging textures are unusable in most situations
        StagingWrite,   // 

        num_Type
    };

    static const uint Flag_None         = 0x0000;
    static const uint Flag_HasSwizzle   = 0x0001;
    static const uint Flag_SNORM        = 0x0002; // texture uses signed normals, ie. when you read values they'll come out -1 to 1 (rather than 0 to 1)
    static const uint Flag_Present      = 0x0004;
    static const uint Flag_Dynamic      = 0x0008; // currently only used on vulkan
    static const uint Flag_PassChain    = 0x0010; // created by (and logically owned) PassChain

    const std::string& GetName() const { return m_name; }
    const Type& GetType() const { return m_type; }

    const uint GetWidth() const { return m_width; }
    const uint GetHeight() const { return m_height; }
    const uint GetDepth() const { return m_depth; }
    const uint GetNumMips() const { return m_numMips; }
    const uint GetNumLayers() const { return m_numLayers; }
    const uint GetFlags() const { return m_flags; }
    const bool IsDynamic() const { return m_flags & Flag_Dynamic; }
    void SetPassChainOwned() { m_flags |= Flag_PassChain; } // should probably aim to keep dynamic flag assignments to a minimum

    void Resize(uint width, uint height) { m_width = width; m_height = height; } // internal use only

protected:
    Texture(const std::string& name, uint width, uint height, uint depth, uint numMips, uint numLayers, Type type, uint flags);
    virtual ~Texture() {}

    void AddRef();
    uint Release();

private:
    std::string m_name;
    Type m_type;
    uint m_width;
    uint m_height;
    uint m_depth;
    uint m_numMips;
    uint m_numLayers;
    uint m_flags;
    uint m_refCount;
};