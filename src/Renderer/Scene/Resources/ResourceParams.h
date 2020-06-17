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
        , m_scale(1.0f)
    {
    }

    bool Matches(const ResourceParams& other) const;

    void SetFlags(const int loadFlags) { m_loadFlags = loadFlags; }
    const int GetFlags() const { return m_loadFlags; }

    void SetScale(float scale) { m_scale = scale; }
    float GetScale() const { return m_scale; }

    void SetAttachObject(SceneObject* parent) { m_parent = parent; }
    SceneObject* GetAttachObject() const { return m_parent; }

    void AddVertexShaderDefine(const ShaderDefine& define) { m_vertexShaderDefines.push_back(define); }
    void AddPixelShaderDefine(const ShaderDefine& define) { m_pixelShaderDefines.push_back(define); }

    void ApplyToShaderCodeSetup(ShaderCodeSetup& vertex, ShaderCodeSetup& pixel) const;

    void ApplyToMaterialSetup(MaterialSetup& materialSetup) const;

private:
    int m_loadFlags;
    float m_scale;
    SceneObject* m_parent;
    ShaderDefineVector m_vertexShaderDefines;
    ShaderDefineVector m_pixelShaderDefines;
};

class ResourceLoader
{
public:
    ResourceLoader() {}
    virtual ~ResourceLoader() {}

    virtual bool SupportsExtension(const char* extension) = 0;
    virtual void Import(const char* filename, const ResourceParams& params, SceneObject* attachObject) = 0;
};
