#pragma once
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class SceneObject;
struct MaterialSetup;

class ResourceParams
{
public:
    static const unsigned int LoadFlags_Default     = 0;
    static const unsigned int LoadFlags_NoLights    = 1;
    static const unsigned int LoadFlags_ForceTransparent = 2;
    static const unsigned int LoadFlags_ForceBackfaceCulling = 4;

    ResourceParams()
        : m_loadFlags(0)
        , m_parent(NULL)
    {
    }

    bool Matches(const ResourceParams& other) const;

    void SetFlags(const int loadFlags) { m_loadFlags = loadFlags; }
    const int GetFlags() const { return m_loadFlags; }

    void SetAttachObject(SceneObject* parent) { m_parent = parent; }
    SceneObject* GetAttachObject() const { return m_parent; }

    void AddVertexShaderDefine(const ShaderDefine& define) { m_vertexShaderDefines.push_back(define); }
    void AddPixelShaderDefine(const ShaderDefine& define) { m_pixelShaderDefines.push_back(define); }

    // TODO: one of these should go
    void ApplyToShaderCodeSetup(ShaderCodeSetup& vertex, ShaderCodeSetup& pixel) const;
    void ApplyToDefinesVector(ShaderDefineVector& vert, ShaderDefineVector& frag) const;

    void ApplyToMaterialSetup(MaterialSetup& materialSetup) const;

private:
    int m_loadFlags;
    SceneObject* m_parent;
    ShaderDefineVector m_vertexShaderDefines;
    ShaderDefineVector m_pixelShaderDefines;
};