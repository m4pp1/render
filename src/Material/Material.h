#pragma once
#include "stdafx.h"

struct MaterialSetup;

class Material
{
public:
    friend class MaterialManager;
    friend class Device;
    friend class Mesh;

    const std::string& GetName() { return m_name; }

    const bool HasDiffuseColour() const { return m_hasDiffuseColour; }
    const bool HasSpecularColour() const { return m_hasSpecularColour; }

protected:
    Material(const MaterialSetup& setup);
    ~Material();

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    ULONG m_refCount;

protected:
    class Texture* m_diffuseTexture;
    class TextureSampler* m_diffuseSampler;

    bool m_hasDiffuseColour;
    DirectX::XMFLOAT4 m_diffuseColour;

    bool m_hasSpecularColour;
    DirectX::XMFLOAT4 m_specularColour;
};