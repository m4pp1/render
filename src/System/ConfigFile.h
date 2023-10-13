// lazy implementation for now
// - could be done with buffer and pointers instead

#pragma once

#include "System/FileSystem.h"
#include <stdio.h>

class ConfigFile
{
private:
    struct KeyValue
    {
        std::string m_key;
        std::string m_value;
    };

public:
    ConfigFile() 
    {
    }

    ConfigFile(const char* filename)
        : ConfigFile()
    {
        Load(filename);
    }

    void Load(const char* filename)
    {
        if (FILE* fin = fopen(filename, "rt"))
        {
            while (!feof(fin))
            {
                char line[512];
                if (fgets(line, sizeof(line), fin) && strlen(line) && SanitiseLine(line))
                {
                    if (line[0] == '[')
                        AddSection(line);
                    else
                        AddKeyValue(line);
                }
            }

            fclose(fin);
        }
    }

    struct Section
    {
        const char* GetValue(const char* reqKey) const
        {
            for (const KeyValue& pair : m_keys)
                if (pair.m_key == reqKey)
                    return pair.m_value.c_str();
            return nullptr;
        }

        void GetBool(const char* key, bool& flag) const
        {
            const char* value = GetValue(key);
            if (value)
                flag = atoi(value);
        }

        std::string m_name;
        std::vector<KeyValue> m_keys;
    };

    const std::vector<Section> GetSections() const { return m_sections; }
    const Section* GetSection(const char* reqSection) const
    {
        for (const Section& section : m_sections)
        {
            if (section.m_name == reqSection)
            {
                return &section;
            }
        }

        return nullptr;
    }

private:
    bool SanitiseLine(char* line)
    {
#if 0 // on linux, opening "rt" on a crlf text file still gets both characters
        line[strlen(line) - 1] = 0;
#else
        for (size_t end = strlen(line); end > 0 && strchr("\r\n", line[end - 1]); --end)
            line[end - 1] = 0;
#endif

        if (char* comment = strchr(line, '#'))
            *comment = 0;

        for (size_t end = strlen(line); end > 0 && line[end - 1] == ' '; --end)
            line[end - 1] = 0;

        return strlen(line);
    }

    void AddSection(char* line)
    {
        char* close = strrchr(line, ']');
        if (close)
        {
            *close = 0;
            const char* name = &line[1];

            Section section;
            section.m_name = name;
            m_sections.push_back(section);
        }
        else
        {
            assert(false);
        }
    }

    void AddKeyValue(char* line)
    {
        char* equals = strchr(line, '=');

        char* key = line;
        char* value = equals + 1;
        *equals = 0;

        if (m_sections.size())
        {
            Section& section = m_sections.back();

            KeyValue keyValue;
            keyValue.m_key = key;
            keyValue.m_value = value;
            section.m_keys.push_back(keyValue);
        }
        else
            assert(false);
    }

    std::vector<Section> m_sections;
};
