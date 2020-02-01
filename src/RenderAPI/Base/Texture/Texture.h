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

    static const UINT Flag_None         = 0x0000;
    static const UINT Flag_HasSwizzle   = 0x0001;
    static const UINT Flag_SNORM        = 0x0002; // texture uses signed normals, ie. when you read values they'll come out -1 to 1 (rather than 0 to 1)
    static const UINT Flag_Present      = 0x0004;

    const std::string& GetName() const { return m_name; }
    const Type& GetType() const { return m_type; }

    const UINT GetWidth() const { return m_width; }
    const UINT GetHeight() const { return m_height; }
    const UINT GetDepth() const { return m_depth; }
    const UINT GetNumMips() const { return m_numMips; }
    const UINT GetNumLayers() const { return m_numLayers; }
    const UINT GetFlags() const { return m_flags; }

    void Resize(UINT width, UINT height) { m_width = width; m_height = height; } // internal use only

protected:
    Texture(const std::string& name, UINT width, UINT height, UINT depht, UINT numMips, UINT numLayers, Type type, UINT flags);
    virtual ~Texture() {}

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    Type m_type;
    UINT m_width;
    UINT m_height;
    UINT m_depth;
    UINT m_numMips;
    UINT m_numLayers;
    UINT m_flags;
    ULONG m_refCount;
};