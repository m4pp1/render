#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include <d3d11.h>

inline char* unwiden(LPCTSTR wideName)
{
    size_t len = (UINT)wcslen(wideName);
    char* buf = new char[len + 1];
    wcstombs_s(NULL, buf, len + 1, wideName, len);

    return buf; // remember to delete[] this
}

template<UINT TNameLength>
inline void SetDebugObjectName(_In_ ID3D11DeviceChild* resource, _In_z_ const char(&name)[TNameLength])
{
    #ifdef DEBUG_USE_OBJECT_NAMES
    HRESULT hr = resource->SetPrivateData(WKPDID_D3DDebugObjectName, TNameLength - 1, name);
    assert(SUCCEEDED(hr));
    #endif
}

inline void SetDebugObjectName(_In_ ID3D11DeviceChild* resource, LPCTSTR wideName)
{
    #ifdef DEBUG_USE_OBJECT_NAMES
    char* buf = unwiden(wideName);

    HRESULT hr = resource->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(buf), buf);
    assert(SUCCEEDED(hr));

    delete[] buf;
    #endif
}

inline void SetDebugObjectName(_In_ ID3D11DeviceChild* resource, const char* name)
{
    #ifdef DEBUG_USE_OBJECT_NAMES
    HRESULT hr = resource->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(name), name);
    assert(SUCCEEDED(hr));
    #endif
}

inline void SetDebugObjectName(_In_ ID3D11DeviceChild* resource, const std::string& name)
{
    SetDebugObjectName(resource, name.c_str());
}

inline void GetDebugObjectName(ID3D11DeviceChild* resource, char* buf, const int bufSz)
{
#ifdef DEBUG_USE_OBJECT_NAMES
    UINT dwBufSz = bufSz;
    HRESULT hr = resource->GetPrivateData(WKPDID_D3DDebugObjectName, &dwBufSz, buf);
    buf[dwBufSz] = 0;
    assert(SUCCEEDED(hr));
#endif
}