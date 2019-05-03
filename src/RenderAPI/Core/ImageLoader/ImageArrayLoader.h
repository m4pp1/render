#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/ImageLoader/ImageLoader.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"

class ImageArrayLoader
{
public:
    ImageArrayLoader(const std::vector<std::string>& filenames);
    ~ImageArrayLoader();

    ImageLoader::LoadResult imageResult;
    unsigned char* allPixels;
    size_t allPixelsSize;

private:
    bool m_createdPixels;
};