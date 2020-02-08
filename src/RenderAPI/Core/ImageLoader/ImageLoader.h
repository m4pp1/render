#pragma once
#include "stdafx.h"

namespace ImageLoader
{
    enum Format
    {
        R8G8B8A8_UNORM,
        R8G8B8A8_SNORM,
        BC1_RGBA_UNORM_BLOCK,
        BC3_UNORM_BLOCK,
        BC4_UNORM_BLOCK,
        BC7_UNORM_BLOCK,
    };

    struct LoadResult
    {
        struct MipData
        {
            uint32_t    width;
            uint32_t    height;
            size_t      offset;
            size_t      rowPitch;
            size_t      size;
        };

        Format          format;
        uint32_t        width;
        uint32_t        height;
        uint32_t        bitsPerPixel;
        uint32_t        numChannels;
        uint32_t        maxMips; // maximum number of mipmaps if we generate down to 1x1
        uint32_t        numMips;
        size_t          firstMipSize;
        MipData         mipData[16];
        size_t          allMipsSize;
        unsigned char*  bytes;

        bool IsSNORM() const { return format == R8G8B8A8_SNORM; } // TODO: return Texture::Flags too, ie. Texture::Flag_SNORM etc
        bool IsCompressed() const;

        bool operator==(const LoadResult& other) const
        {
            return
                format == other.format &&
                width == other.width &&
                height == other.height &&
                bitsPerPixel == other.bitsPerPixel &&
                numChannels == other.numChannels &&
                numMips == other.numMips &&
                firstMipSize == other.firstMipSize &&
                allMipsSize == other.allMipsSize;
        }
    };

    bool Load(const char* filename, const uint32_t requestedNumChannels, LoadResult& result);
    void Free(unsigned char* bytes);
}