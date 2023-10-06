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

    // we'll just make the interface 'cwd':
    // - removes pathing complications (cd can just be relative)
    // - avoids platform specific filespec matching
    class DirIter
    {
    public:
        struct File
        {
            std::string m_name;
            bool m_isDir;
        };

        DirIter() {}
        virtual bool Next(File& file) = 0;

    protected:
        friend DirIter* CreateDirIter();

        DirIter(const DirIter&);
    };
    DirIter* CreateDirIter();
}
