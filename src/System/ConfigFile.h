// lazy implementation for now
// - could be done with buffer and pointers instead

#pragma once

#include "System/FileSystem.h"
#include <stdio.h>

class ConfigFile
{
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

    // predictable interface
    bool SetSection(const char* reqSection)
    {
        m_currSection = nullptr;

        for (const Section& section : m_sections)
        {
            if (section.m_name == reqSection)
            {
                m_currSection = &section;
                break;
            }
        }

        return (m_currSection != nullptr);
    }

    const char* Get(const char* reqKey) const
    {
        if (m_currSection)
        {
            return m_currSection->GetValue(reqKey);
        }

        return nullptr;
    }

    void GetBool(const char* key, bool& flag) const
    {
        const char* value = Get(key);
        if (value)
            flag = atoi(value);
    }

    // suprise interface: it's conveneint to be able to have duplicate section names, so we need an iterator
    struct KeyValue;
    struct Section
    {
        const char* GetValue(const char* reqKey) const
        {
            for (const KeyValue& pair : m_keys)
                if (pair.m_key == reqKey)
                    return pair.m_value.c_str();
            return nullptr;
        }

        std::string m_name;
        std::vector<KeyValue> m_keys;
    };

    const std::vector<Section> GetSections() { return m_sections; }
    void SetSection(const Section* section) { m_currSection = section; }

private:
    bool SanitiseLine(char* line)
    {
        line[strlen(line) - 1] = 0;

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

    struct KeyValue
    {
        std::string m_key;
        std::string m_value;
    };

    std::vector<Section> m_sections;
    const Section* m_currSection = nullptr;
};
