#include "stdafx.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"

void TextureSetup::Init(const std::string& filename)
{
    m_name = filename;

    m_filenames.clear();
    m_filenames.push_back(filename);
}

void TextureSetup::InitCubeMap(const std::string& filename)
{
    const unsigned int numFaces = 6;

    const char* axisNames[] = // order from https://msdn.microsoft.com/en-us/library/windows/desktop/ff476906(v=vs.85).aspx
    {
        "posx",
        "negx",
        "posy",
        "negy",
        "posz",
        "negz",
    };
    assert(sizeof(axisNames) / sizeof(axisNames[0]) == numFaces);

    const char* ext = strrchr(filename.c_str(), '.');
    assert(ext);

    std::string baseName(filename);
    baseName.resize(ext - filename.c_str());

    m_filenames.clear();

    for (unsigned int i = 0; i < numFaces; ++i)
    {
        std::string sideName(baseName);
        sideName.append("-");
        sideName.append(axisNames[i]);
        sideName.append(ext);

        m_filenames.push_back(sideName);
    }

    m_name = filename;
    m_isCubeMap = true;
}

void TextureSetup::InitArray(const std::string& name, const std::vector<std::string>& filenames)
{
    m_name = name;
    m_filenames = filenames;
}