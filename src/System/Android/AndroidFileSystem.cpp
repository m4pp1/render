#include "stdafx.h"
#include "System/Android/AndroidFileSystem.h"
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>

namespace FileSystem
{
    std::string                 g_appDataPath;
    std::string                 g_tempPath;

    std::vector<std::string>    g_pathStack;

    void AndroidPreInit(const char* externalPath, const char* tempPath)
    {
        g_appDataPath = externalPath;
        g_tempPath = tempPath;

        // TODO: probably move this to Init()
        // i don't think anything should access filesystem before that
        int status = chdir(externalPath);
        assertm(!status, "chdir(%s) failed", externalPath);

        FILE* fin = fopen("ibmcgafont.tga", "rb");
        if (fin != nullptr)
            fclose(fin);
        else
            status = errno;
    }

    void Init()
    {
    }

    std::string GetAppDataPath()
    {
        return g_appDataPath;
    }

    std::string GetTempPath()
    {
        return g_tempPath;
    }

    std::string GetCWD()
    {
        char path[512];
        getcwd(path, sizeof(path));
        return std::string(path);
    }

    bool SetCWD(const std::string& path)
    {
        int status = chdir(path.c_str());
        return (status == 0);
    }

    bool PushCWD(const std::string& newPath)
    {
        std::string cwd = GetCWD();
        g_pathStack.push_back(cwd);

        return SetCWD(newPath.c_str());
    }

    void PopCWD()
    {
        std::string cwd = g_pathStack.back();
        g_pathStack.pop_back();

        chdir(cwd.c_str()); // nb. call os function directly or we'll add the filesystem root twice
    }

    void SplitFilename(const std::string& input, std::string& dir, std::string& name, std::string& ext)
    {
        std::string fullName(input);

        int extPos = fullName.rfind('.');
        assert(extPos != std::string::npos);
        ext = fullName.substr(extPos + 1);

        // TODO: probably need to decide which slash style we're going for externally
        int slashPos = fullName.rfind('/');
        assert(slashPos != std::string::npos);
        name = fullName.substr(slashPos + 1, extPos - (slashPos+1));

        dir = fullName.substr(0, slashPos);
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
        // early out if directory already exists
        struct stat st;
        if (stat(path.c_str(), &st) == 0)
            return true;

        // try to create it, return on success
        if (!mkdir(path.c_str(), 0777))
            return true;

        return false;
    }

    // well, posix-ish, see answers to
    // https://stackoverflow.com/questions/23958040/checking-if-a-dir-entry-returned-by-readdir-is-a-directory-link-or-file-dent
    class CPosixDirIter : public DirIter
    {
    public:
        CPosixDirIter()
                : DirIter()
                , m_dirent(nullptr)
        {
            m_dir = opendir("./");
            if (m_dir)
                m_dirent = readdir(m_dir);
        }

        ~CPosixDirIter()
        {
            if (m_dir)
                closedir(m_dir);
        }

        virtual bool Next(File& file) override
        {
            if (m_dirent == nullptr)
                return false;

            file.m_name = m_dirent->d_name;
            file.m_isDir = (m_dirent->d_type == DT_DIR);

            m_dirent = readdir(m_dir);

            return true;
        }

    private:
        DIR* m_dir;
        dirent* m_dirent;
    };

    DirIter* CreateDirIter()
    {
        return new CPosixDirIter();
    }
}