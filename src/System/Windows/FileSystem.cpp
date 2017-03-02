#include "stdafx.h"
#include "System/FileSystem.h"

namespace FileSystem
{
    std::string g_appDataPath;
    std::vector<std::string> g_pathStack;

    void Init()
    {
        g_appDataPath = GetCWD();
    }

    std::string GetAppDataPath()
    {
        return g_appDataPath;
    }

    std::string GetCWD()
    {
        char path[512];
        GetCurrentDirectoryA(sizeof(path), path);
        return std::string(path);
    }

    bool SetCWD(const std::string& path)
    {
        return (SetCurrentDirectoryA(path.c_str()) == TRUE);
    }

    bool PushCWD(const std::string& newPath)
    {
        std::string cwd = GetCWD();
        g_pathStack.push_back(cwd);

        return SetCWD(newPath);
    }

    void PopCWD()
    {
        std::string cwd = g_pathStack.back();
        g_pathStack.pop_back();

        SetCWD(cwd);
    }

    void SplitFilename(const std::string& input, std::string& dir, std::string& name, std::string& ext)
    {
        std::string fullName(input);

        char* foundExt = const_cast<char*>(strrchr(fullName.c_str(), '.'));
        *foundExt = 0;

        char* foundSlash = const_cast<char*>(strrchr(fullName.c_str(), '\\'));
        *foundSlash = 0;

        dir = fullName;
        name = foundSlash + 1;
        ext = foundExt + 1;
    }

    bool Exists(const std::string& filename)
    {
        bool exists = false;

        FILE* fin;
        if (fopen_s(&fin, filename.c_str(), "rb") == 0)
        {
            exists = true;
            fclose(fin);
        }

        return exists;
    }
}