#pragma once
#include <stdint.h>

// from https://create.stephan-brumme.com/crc32/#bitwise
inline uint32_t crc32_bitwise(const void* data, size_t length, uint32_t previousCrc32 = 0)
{
    const uint32_t Polynomial = 0xEDB88320;

    uint32_t crc = ~previousCrc32; // same as previousCrc32 ^ 0xFFFFFFFF
    unsigned char* current = (unsigned char*)data;
    while (length--)
    {
        crc ^= *current++;
        for (unsigned int j = 0; j < 8; j++)
            if (crc & 1)
                crc = (crc >> 1) ^ Polynomial;
            else
                crc = crc >> 1;
    }
    return ~crc; // same as crc ^ 0xFFFFFFFF
}

class RollingCRC
{
public:
    RollingCRC()
        : m_crc(0)
    {
    }

    void Add(const void* data, size_t length)
    {
        m_crc = crc32_bitwise(data, length, m_crc);
    }

    void Add(char* string)
    {
        Add(string, strlen(string));
    }

    void Add(const char* string)
    {
        Add(string, strlen(string));
    }

    void Add(const std::string& string)
    {
        Add(string.c_str());
    }

    void Add(std::string& string)
    {
        Add(string.c_str());
    }

    template<typename T>
    void Add(T data)
    {
        Add(&data, sizeof(data));
    }

    uint32_t Get() const { return m_crc; }

private:
    uint32_t m_crc;
};