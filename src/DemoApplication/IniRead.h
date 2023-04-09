// lazy implementation for now
// - no section support
// - could be done with buffer and pointers instead

#pragma once

#include "System/FileSystem.h"
#include <stdio.h>

class IniRead
{
public:
    IniRead(const char* filename)
    {
        FILE* fin = fopen(filename, "rt");
        if (fin)
        {
            while (!feof(fin))
            {
                char line[512];
                if (fgets(line, sizeof(line), fin) && strlen(line))
                {
                    line[strlen(line) - 1] = 0;

                    char* equals = strchr(line, '=');
                    if (equals)
                    {
                        char* key = line;
                        char* value = equals + 1;
                        *equals = 0;

                        m_section[key] = value;
                    }
                }
            }

            fclose(fin);
        }
    }

    const char* Get(const char* key)
    {
        TMap::const_iterator iter = m_section.find(key);
        if (iter != m_section.end())
            return iter->second.c_str();

        return nullptr;
    }

    void GetBool(const char* key, bool& flag)
    {
        const char* value = Get(key);
        if (value)
            flag = atoi(value);
    }

private:
    typedef std::map<std::string, std::string> TMap;
    TMap m_section;
};
