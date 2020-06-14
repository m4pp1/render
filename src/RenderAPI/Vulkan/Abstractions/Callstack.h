#pragma once
#include "stdafx.h"

class CallstackResolve
{
public:
    typedef std::vector<std::string> TResolvedCallstack;

    CallstackResolve();

    uint RegisterCurrentCallstack(const size_t numSkip);
    const TResolvedCallstack* Get(uint hash) const;

private:
    struct UnresolvedCallstack
    {
        static const int MaxBacktrace = 64;

        uint hash;
        void* callstack[MaxBacktrace];
        int num;
    };

    void GetCallstack(UnresolvedCallstack& unresolvedCallstack, const size_t numSkip);
    void Resolve(UnresolvedCallstack& unresolvedCallstack, TResolvedCallstack& resolvedCallstack);

private:
    typedef std::map<uint, TResolvedCallstack> TCallstackMap;
    TCallstackMap m_resolvedCallstacks;
};