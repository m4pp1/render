#include "stdafx.h"
#include "Callstack.h"

#include <inttypes.h>
#pragma warning(disable : 4091)
#include <dbghelp.h>
#pragma warning(default : 4091)
#pragma comment(lib, "dbghelp.lib")

CallstackResolve::CallstackResolve()
{
    SymInitialize(GetCurrentProcess(), NULL, TRUE);
}

ULONG CallstackResolve::RegisterCurrentCallstack(const size_t numSkip)
{
    UnresolvedCallstack unresolvedCallstack;
    GetCallstack(unresolvedCallstack, numSkip);

    TCallstackMap::iterator iter = m_resolvedCallstacks.find(unresolvedCallstack.hash);
    if (iter == m_resolvedCallstacks.end())
    {
        TResolvedCallstack resolvedCallstack;
        Resolve(unresolvedCallstack, resolvedCallstack);

        m_resolvedCallstacks[unresolvedCallstack.hash] = resolvedCallstack;
    }

    return unresolvedCallstack.hash;
}

const CallstackResolve::TResolvedCallstack* CallstackResolve::Get(ULONG hash) const
{
    TCallstackMap::const_iterator iter = m_resolvedCallstacks.find(hash);

    if (iter != m_resolvedCallstacks.end())
        return &iter->second;

    return nullptr;
}

void CallstackResolve::GetCallstack(UnresolvedCallstack& unresolvedCallstack, const size_t numSkip)
{
    unresolvedCallstack.num = CaptureStackBackTrace((DWORD)numSkip, UnresolvedCallstack::MaxBacktrace, unresolvedCallstack.callstack, &unresolvedCallstack.hash);
}

void CallstackResolve::Resolve(UnresolvedCallstack& unresolvedCallstack, TResolvedCallstack& resolvedCallstack)
{
    HANDLE process = GetCurrentProcess();

    const int TraceMaxFunctionNameLength = 1024;
    SYMBOL_INFO *symbol = (SYMBOL_INFO *)malloc(sizeof(SYMBOL_INFO) + (TraceMaxFunctionNameLength - 1) * sizeof(TCHAR));
    symbol->MaxNameLen = TraceMaxFunctionNameLength;
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);

    DWORD displacement;
    IMAGEHLP_LINE64 *line = (IMAGEHLP_LINE64 *)malloc(sizeof(IMAGEHLP_LINE64));
    line->SizeOfStruct = sizeof(IMAGEHLP_LINE64);

    for (USHORT i = 0; i < unresolvedCallstack.num; ++i)
    {
        DWORD64 address = (DWORD64)(unresolvedCallstack.callstack[i]);
        BOOL ok = SymFromAddr(process, address, NULL, symbol);

        char buf[TraceMaxFunctionNameLength];
        if (ok)
        {
            if (SymGetLineFromAddr64(process, address, &displacement, line))
                sprintf_s(buf, "@%016" PRIx64 " %s (%s#%d)", symbol->Address, symbol->Name, line->FileName, line->LineNumber);
            else
                sprintf_s(buf, "@%016" PRIx64 " %s", symbol->Address, symbol->Name);
        }
        else
            sprintf_s(buf, "@%016" PRIx64 " ???", address);

        resolvedCallstack.push_back(buf);
    }
}
