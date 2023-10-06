#include "stdafx.h"
#include "System/FileSystem.h"

namespace FileSystem
{
    std::string g_appDataPath;
    std::string g_tempPath;
    std::vector<std::string> g_pathStack;

    void Init()
    {
        g_appDataPath = GetCWD() + "/";
        g_tempPath = GetCWD() + "/../temp/";
    }

    std::string GetAppDataPath()
    {
        return g_appDataPath;
    }

    std::string GetTempPath()
    {
        // to keep things simple, just return the data directory
        return g_tempPath;
    }

    // convert path to linux style slashes, this is a bit dodgy, but windows tolerates it
    // and it makes code which searches for path delimiters elsewhere more portable
    void ConvertPathToLinux(char* path)
    {
        for (char* c = path; *c; c++)
            if (*c == '\\')
                *c = '/';
    }

    std::string GetCWD()
    {
        char path[512];
        GetCurrentDirectoryA(sizeof(path), path);

        ConvertPathToLinux(path);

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
        //ConvertPathToLinux((char*)fullName.c_str()); << try to avoid this. ideally patch windows paths in caller in exceptional cases where it occurs

        char* foundExt = const_cast<char*>(strrchr(fullName.c_str(), '.'));
        *foundExt = 0;

        char* foundSlash = const_cast<char*>(strrchr(fullName.c_str(), '/'));
        *foundSlash = 0;

        dir = fullName;
        name = foundSlash + 1;
        ext = foundExt + 1;
    }

    bool Exists(const std::string& filename)
    {
        bool exists = false;

        FILE* fin = fopen(filename.c_str(), "rb");
        if (fin)
        {
            exists = true;
            fclose(fin);
        }

        return exists;
    }

    bool CreateDirectory(const std::string& path)
    {
        if (CreateDirectoryA(path.c_str(), nullptr))
            return true;

        if (GetLastError() == ERROR_ALREADY_EXISTS)
            return true;

        return false;
    }

    class CWindowsDirIter : public DirIter
    {
    public:
        CWindowsDirIter()
            : DirIter()
            , m_ok(false)
        {
            m_handle = FindFirstFileA("*.*", &m_findData);
            m_ok = (m_handle != INVALID_HANDLE_VALUE);
        }

        virtual bool Next(File& file) override
        {
            if (!m_ok)
                return false;

            file.m_name = m_findData.cFileName;
            file.m_isDir = (m_findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

            m_ok = FindNextFileA(m_handle, &m_findData);

            return true;
        }

    private:
        WIN32_FIND_DATAA m_findData;
        HANDLE m_handle;
        BOOL m_ok;
    };

    DirIter* CreateDirIter()
    {
        return new CWindowsDirIter();
    }
}