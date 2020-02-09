#pragma once

// note: this uses the secure string functions so
// - your string may be truncated if it overflows
// - you are accepting the cost of explicit truncation checks
template<int Size>
class FixedString
{
public:
    FixedString() {}

    FixedString(const char* text) { strcpy_s(m_text, text); }
    void append(const char* text) { strcat_s(m_text, text); }

    operator const char*() const { return m_text; }
    operator char*() { return m_text; }

    char m_text[Size];
};
