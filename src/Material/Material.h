#pragma once
#include "stdafx.h"

class Material
{
public:
    friend class MaterialManager;
    friend class Device;

    const std::string& GetName() { return m_name; }

protected:
    Material(const std::string& name, struct aiMaterial* data);
    ~Material();

    void AddRef();
    ULONG Release();

private:
    const std::string& m_name;
    ULONG m_refCount;

protected:
    class Texture* m_diffuseTexture;
    class TextureSampler* m_diffuseSampler;
};