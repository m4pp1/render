#pragma once
#include "stdafx.h"

struct MaterialSetup;
struct TextureSetup;
class Texture;
class TextureSampler;

class Material
{
public:
    friend class MaterialManager;
    friend class Device;
    friend class Mesh;

    struct Slot
    {
        Slot() : m_texture(NULL) {}

        void Init(const TextureSetup& setup);
        void Free();

        const Slot* Get() const { return (m_texture != NULL) ? this : NULL; }

        Texture* m_texture;
        TextureSampler* m_sampler;
        unsigned int m_uvChannel;
    };

    const std::string& GetName() { return m_name; }

    const bool HasDiffuseColour() const  { return m_hasDiffuseColour; }
    const bool HasSpecularColour() const { return m_hasSpecularColour; }

    const Slot* GetDiffuseTexture() const { return m_diffuse.Get(); }
    const Slot* GetHeightTexture() const  { return m_height.Get(); }
    const Slot* GetNormalTexture() const  { return m_normal.Get(); }

protected:
    Material(const MaterialSetup& setup);
    virtual ~Material();

    void AddRef();
    ULONG Release();

private:
    std::string m_name;
    ULONG m_refCount;

protected:
    Slot m_diffuse;
    Slot m_normal;

    Slot m_height;
    float m_oneOverHeightMapW;
    float m_oneOverHeightMapH;

    bool m_hasDiffuseColour;
    DirectX::XMFLOAT4 m_diffuseColour;

    bool m_hasSpecularColour;
    DirectX::XMFLOAT4 m_specularColour;
};