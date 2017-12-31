#include "stdafx.h"
#include "Texture/TextureSetup.h"

void TextureSetup::Init(const std::string& filename)
{
    m_name = filename;
    m_filenames.push_back(filename);
}

void TextureSetup::Init(const std::string& name, const std::vector<std::string>& filenames)
{
    m_name = name;
    m_filenames = filenames;
}