#include "stdafx.h"
#include "RenderAPI/Core/ImageLoader/ImageArrayLoader.h"
#include "System/FileSystem.h"

ImageArrayLoader::ImageArrayLoader(const std::vector<std::string>& filenames)
{
    std::vector<unsigned char*> pixels;

    // load all images
    bool first = true;
    for (std::vector<std::string>::const_iterator iter = filenames.begin(); iter != filenames.end(); ++iter, first = false)
    {
        const char* filename = iter->c_str();

        ImageLoader::LoadResult fileResult;
        bool ok = ImageLoader::Load(filename, 4, fileResult);

        assertm(ok, "failed to load [%s], cwd [%s]", filename, FileSystem::GetCWD().c_str());

        if (first)
            imageResult = fileResult;
        else
            assert(imageResult == fileResult);

        pixels.push_back(fileResult.bytes);
    }

    allPixels = imageResult.bytes;
    allPixelsSize = imageResult.allMipsSize;

    // if multiple files, move all into a single linear block: file major, mip minor
    if (filenames.size() > 1)
    {
        allPixelsSize = imageResult.allMipsSize * pixels.size();
        allPixels = new unsigned char[allPixelsSize];

        unsigned char* writePtr = allPixels;
        for (std::vector<unsigned char*>::const_iterator iter = pixels.begin(); iter != pixels.end(); ++iter)
        {
            unsigned char* pixels = *iter;

            memcpy(writePtr, pixels, imageResult.allMipsSize);
            writePtr += imageResult.allMipsSize;

            ImageLoader::Free(pixels);
        }

    }
    else
    {
        allPixelsSize = imageResult.allMipsSize;
        allPixels = imageResult.bytes;
    }

    imageResult.bytes = nullptr; // null this to avoid ambiguity
}

ImageArrayLoader::~ImageArrayLoader()
{
    if (m_createdPixels)
        delete[] allPixels;
    else
        ImageLoader::Free(allPixels);
}