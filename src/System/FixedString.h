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

// note: this uses the secure string functions so
// - your string may be truncated if it overflows
// - you are accepting the cost of explicit truncation checks
template<int Size>
class TruncatingFixedString : public FixedString<Size>
{
public:
    TruncatingFixedString(const char* text) { strcpy_s(FixedString<Size>::m_text, text); }
    void append(const char* text) { strcat_s(FixedString<Size>::m_text, text); }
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
        strcpy_s(FixedString<Size>::m_text, text);
    }

    void append(const char* text)
    {
        assert(strlen(text) + strlen(FixedString<Size>::m_text) < Size);
        strcat_s(FixedString<Size>::m_text, text);
    }
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
