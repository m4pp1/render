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
    const bool HasDiffuseTexture() const { return (m_diffuseTexture != NULL); }
    const bool HasHeightTexture() const { return (m_heightTexture != NULL);  }
    const bool HasNormalTexture() const { return (m_normalTexture != NULL); }

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    ULONG m_refCount;

protected:
    class Texture* m_diffuseTexture;
    class TextureSampler* m_diffuseSampler;

    class Texture* m_normalTexture;
    class TextureSampler* m_normalSampler;

    class Texture* m_heightTexture;
    class TextureSampler* m_heightSampler;
    float m_oneOverHeightMapW;
    float m_oneOverHeightMapH;

    bool m_hasDiffuseColour;
    DirectX::XMFLOAT4 m_diffuseColour;

    bool m_hasSpecularColour;
    DirectX::XMFLOAT4 m_specularColour;
};