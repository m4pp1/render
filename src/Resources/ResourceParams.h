#pragma once
#include "Shader/ShaderCodeSetup.h"

class ResourceParams
{
public:
    static const unsigned int LoadFlags_Default     = 0;
    static const unsigned int LoadFlags_NoLights    = 1;

    ResourceParams()
        : m_loadFlags(0)
    {
    }

    bool Matches(const ResourceParams& other) const;

    void SetFlags(const int loadFlags) { m_loadFlags = loadFlags; }
    const int GetFlags() const { return m_loadFlags; }

    void AddVertexShaderDefine(const ShaderDefine& define) { m_vertexShaderDefines.push_back(define); }
    void AddPixelShaderDefine(const ShaderDefine& define) { m_pixelShaderDefines.push_back(define); }

    void ApplyToShaderCodeSetup(ShaderCodeSetup& vertex, ShaderCodeSetup& pixel) const;

private:
    int m_loadFlags;
    ShaderDefineVector m_vertexShaderDefines;
    ShaderDefineVector m_pixelShaderDefines;
};