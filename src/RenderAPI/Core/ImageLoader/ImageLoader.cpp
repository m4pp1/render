// good doc on dds compression formats (with bpp table): http://www.reedbeta.com/blog/understanding-bcn-texture-compression-formats/
#include "stdafx.h"
#include "RenderAPI/Core/ImageLoader/ImageLoader.h"
#include "System/Timer.h"
#include "System/Log.h"
#include "System/FileSystem.h"

// favour NV_DDS as it has fewer dependencies, leaving DirectXTex in for testing
#define USE_NV_DDS

#ifdef USE_NV_DDS
#include "contrib/nv_dds/nv_dds.h"
#else
// DirectXTex: can we use https://gist.github.com/ousttrue/282897 or something similarly lightweight instead? i don't like this dependency
#include "contrib/DirectXTex/src/DirectXTex.h"
#endif

// stbi
#define STB_IMAGE_IMPLEMENTATION // effectively: produce code, not just prototypes
#include "contrib/stb/stb_image.h"

//#define DEBUG_IMAGE_LOADER_TIMER

namespace ImageLoader
{
    bool is_dds(const char* filename)
    {
        // (when present) android paths tend to have dots in them anyway, so do a little more work
        const char* slash = strrchr(filename, '/');
        if (slash)
            filename = slash + 1;

        const char* dot = strrchr(filename, '.');
#ifdef ANDROID // HACK: should probably move to this tbh
        return (dot && !strcasecmp(dot + 1, "dds")) || !dot; // !dot is a hack for XBMs written by w2mesh loader
#else
        return (dot && !_stricmp(dot + 1, "dds"));
#endif
    }

    // note: this must use malloc() or the corresponding free() won't work
    unsigned char* dds_load(char const* filename, int* x, int* y, int* numChannels, int req_comp, Format& format, size_t& allMipsImageSize, size_t& imageSize, uint32_t& numMips, uint32_t& rowPitchMul)
    {
#ifdef USE_NV_DDS
        nv_dds::CDDSImage loader;

        assertm(FileSystem::Exists(filename), "%s: exists failed", filename);

        loader.load(filename, false);
        *x = loader.get_width();
        *y = loader.get_height();

        numMips = 1 + loader.get_num_mipmaps(); // nv_dds doesn't count the main image as a mipmap
        imageSize = loader.get_size();

        allMipsImageSize = imageSize;
        for (unsigned int mip = 0; mip < loader.get_num_mipmaps(); ++mip)
            allMipsImageSize += loader.get_mipmap(mip).get_size();

        unsigned char* bytes = (unsigned char*)malloc(allMipsImageSize);
        unsigned char* out = bytes;
        for (unsigned int outMip = 0; outMip < numMips; ++outMip)
        {
            const uint8_t* data;
            size_t size;

            if (!outMip)
            {
                data = loader;
                size = loader.get_size();
            }
            else
            {
                const nv_dds::CSurface& surface = loader.get_mipmap(outMip - 1);
                data = surface;
                size = surface.get_size();
            }

            memcpy(out, data, size);
            out += size;
        }

        unsigned int dxFormat = loader.get_format();
        switch (dxFormat)
        {
        case 0x83f1: // GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
            format = BC1_RGBA_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4; // compressed formats have specific rowPitch requirements
            break;
        case 0x83F3: // GL_COMPRESSED_RGBA_S3TC_DXT5_EXT
            format = BC3_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4; // compressed formats have specific rowPitch requirements
            break;
        case 0x8E8C: // GL_COMPRESSED_RGBA_BPTC_UNORM
            format = BC7_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4;
            break;
        case 0x8DBB: // GL_COMPRESSED_RED_RGTC1
            format = BC4_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4;
            break;
        case GL_RGBA: // idk how i can tell UNORM from SNORM. atm i only have SNORM and use used BC* for anything else
            format = R8G8B8A8_SNORM;
            *numChannels = 4;
            break;
        default:
            assert(false);
            break;
        }

        return bytes;
#else
        size_t len = strlen(filename);
        wchar_t* wideFilename = new wchar_t[len + 1];
        mbstowcs_s(NULL, wideFilename, len + 1, filename, len);

        DirectX::ScratchImage scratch;
        DirectX::TexMetadata meta;
        HRESULT hr = DirectX::LoadFromDDSFile(wideFilename, 0, &meta, scratch);
        assertm(hr == S_OK, "%s: load failed %08x", filename, hr);

        // note: this can actually load multiple mips and can handle image arrays, my proto won't handle that though
        *x = (int)meta.width;
        *y = (int)meta.height;

        // to force a dds to be _SNORM (which means we can avoid the x2bias, ie. *2 -1) use:
        // C:\src\DirectXTex-master\Texconv\Bin\Desktop_2015\x64\Debug\texconv.exe -y -f R8G8B8A8_SNORM NormalMap.png
        // afaik this is setting dxgiFormat in the DDS_HEADER_DXT10 extended header (xnview doesn't detect this)
        // i'd noted before that it needs -x2bias, but that doesn't seem as important
        // converting directly from jpg to dds caused problems for water, going via png helped
        switch (meta.format)
        {
        case DXGI_FORMAT_R8G8B8A8_UNORM:
            format = R8G8B8A8_UNORM;
            *numChannels = 4;
            break;
        case DXGI_FORMAT_R8G8B8A8_SNORM:
            format = R8G8B8A8_SNORM;
            *numChannels = 4;
            break;
        case DXGI_FORMAT_BC1_UNORM:
            format = BC1_RGBA_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4; // compressed formats have specific rowPitch requirements
            break;
        case DXGI_FORMAT_BC3_UNORM:
            format = BC3_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4;
            break;
        case DXGI_FORMAT_BC4_UNORM:
            format = BC4_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4;
            break;
        case DXGI_FORMAT_BC7_UNORM:
            format = BC7_UNORM_BLOCK;
            *numChannels = 1;
            rowPitchMul = 4;
            break;
        default:
            assertm(false, "%08x: unhandled texture format", meta.format);
        }

        size_t size = scratch.GetPixelsSize();
        unsigned char* bytes = (unsigned char*)malloc(size);
        memcpy(bytes, scratch.GetPixels(), size);

        allMipsImageSize = size;
        imageSize = scratch.GetImage(0, 0, 0)->slicePitch;
        numMips = (uint32_t)meta.mipLevels;
        return bytes;
#endif
    }

    unsigned char* load(char const* filename, int* x, int* y, int* numChannels, int req_comp, Format& format, size_t& allMipsImageSize, size_t& imageSize, uint32_t& numMips, uint32_t& rowPitchMul)
    {
        if (is_dds(filename))
            return dds_load(filename, x, y, numChannels, req_comp, format, allMipsImageSize, imageSize, numMips, rowPitchMul);

        format = R8G8B8A8_UNORM;
        unsigned char* bytes = stbi_load(filename, x, y, numChannels, req_comp);
        assertm(bytes, "stbi_load(%s) failed: %s", filename, stbi_failure_reason());
        allMipsImageSize = *x * *y * 4;
        imageSize = allMipsImageSize;
        numMips = 1;
        return bytes;
    }

    void free(void* retval_from_stbi_load)
    {
        return stbi_image_free(retval_from_stbi_load);
    }

    bool Load(const char* filename, const uint32_t requestedNumChannels, LoadResult& result)
    {
        #ifdef DEBUG_IMAGE_LOADER_TIMER
        Timer timer;
        #endif

        int x, y, numChannels;
        uint32_t rowPitchMul = 1;
        result.bytes = load(
            filename,
            &x,
            &y,
            &numChannels,
            requestedNumChannels,
            result.format,
            result.allMipsSize,
            result.firstMipSize,
            result.numMips,
            rowPitchMul);

        if (result.bytes == nullptr)
            return false; // fail early

        result.width = x;
        result.height = y;
        result.numChannels = numChannels;
        result.bitsPerPixel = (uint32_t)((8 * result.firstMipSize) / (result.width * result.height));
        result.maxMips = static_cast<uint32_t>(std::floor(std::log2(std::max(result.width, result.height)))) + 1;

        assert(result.numMips <= ARRAY_SIZE(result.mipData));
        uint32_t mipWidth = result.width;
        uint32_t mipHeight = result.height;
        size_t bufferOffset = 0;
        for (uint32_t mip = 0; mip < result.maxMips; ++mip)
        {
            LoadResult::MipData& mipData = result.mipData[mip];

            mipData.width  = mipWidth;
            mipData.height = mipHeight;
            mipData.offset = bufferOffset;
            mipData.rowPitch = (mipWidth * result.bitsPerPixel * rowPitchMul) / 8;
            mipData.size = mipData.rowPitch * mipHeight;

            uint32_t blockPaddedMipWidth  = std::max(rowPitchMul, mipWidth);
            uint32_t blockPaddedMipHeight = std::max(rowPitchMul, mipHeight);

            bufferOffset += (blockPaddedMipWidth * blockPaddedMipHeight * result.bitsPerPixel) / 8;

            // indepdendently reduce dimensions
            if (mipWidth > 1) mipWidth /= 2;
            if (mipHeight > 1) mipHeight /= 2;
        }

        #ifdef DEBUG_IMAGE_LOADER_TIMER
        Log("%s: loaded in %.04f seconds\n", filename, timer.Update());
        #endif

        return true;
    }

    void Free(unsigned char* bytes)
    {
        free(bytes);
    }

    bool LoadResult::IsCompressed() const
    {
        switch (format)
        {
        case R8G8B8A8_UNORM:
        case R8G8B8A8_SNORM:
            return false;
        case BC1_RGBA_UNORM_BLOCK:
        case BC3_UNORM_BLOCK:
        case BC4_UNORM_BLOCK:
        case BC7_UNORM_BLOCK:
            return true;
        }

        assert(false);
        return false;
    }
}
