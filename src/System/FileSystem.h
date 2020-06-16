#pragma once
#include "stdafx.h"

namespace FileSystem
{
    void Init();

    std::string GetAppDataPath();
    std::string GetTempPath();

    std::string GetCWD();
    bool SetCWD(const std::string& path);

    bool PushCWD(const std::string& newPath);
    void PopCWD();

    void SplitFilename(const std::string& input, std::string& dir, std::string& name, std::string& ext);
    bool Exists(const std::string& filename);
    bool CreateDirectory(const std::string& path);
}
