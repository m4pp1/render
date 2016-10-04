#include "stdafx.h"
#include <d3dcommon.h>
#pragma once

class ShaderCode
{
public:
    enum Type
    {
        Vertex,
        Pixel,

        Num
    };

    static ShaderCode* Compile(const ShaderCode::Type type, LPCWSTR file, LPCSTR entryPoint = "main");
    ~ShaderCode();

    LPVOID GetBufferPointer(void) { assert(m_blob);  return m_blob->GetBufferPointer(); }
    SIZE_T GetBufferSize(void) { assert(m_blob); return m_blob->GetBufferSize(); }
    Type GetType() { return m_type;  }

private:
    ShaderCode(Type type, ID3DBlob* blob);
    ShaderCode(const ShaderCode&);

    Type m_type;
    ID3DBlob* m_blob;
};
