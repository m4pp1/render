#pragma once

template<int Size>
class FixedString
{
public:
    FixedString() {}

    operator const char*() const { return m_text; }
    operator char*() { return m_text; }

    char m_text[Size];
};

// note: this uses the secure string functions so (EDIT:maybe it did once, but it doesn't now)
// - your string may be truncated if it overflows
// - you are accepting the cost of explicit truncation checks
template<int Size>
class TruncatingFixedString : public FixedString<Size>
{
public:
    TruncatingFixedString(const char* text)
    {
        if (strlen(text) < Size)
            strcpy(FixedString<Size>::m_text, text);
        else
        {
            strncpy(FixedString<Size>::m_text, text, Size - 1);
            FixedString<Size>::m_text[Size - 1] = 0;
        }
    }
    void append(const char* text)
    {
        size_t newLen = strlen(FixedString<Size>::m_text) + strlen(text);
        if (newLen < Size)
        {
            strcat(FixedString<Size>::m_text, text);
        }
        else
        {
            size_t nCopy = (Size - strlen(FixedString<Size>::m_text)) - 1;
            strncat(FixedString<Size>::m_text, text, nCopy);
            FixedString<Size>::m_text[nCopy] = 0;
        }
    }
};

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
template<int Size>
class AssertingFixedString : public FixedString<Size>
{
public:
    AssertingFixedString(const char* text)
    {
        assert(strlen(text) < Size);
        strcpy(FixedString<Size>::m_text, text);
    }

    void append(const char* text)
    {
        assert(strlen(text) + strlen(FixedString<Size>::m_text) < Size);
        strcat(FixedString<Size>::m_text, text);
    }
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
