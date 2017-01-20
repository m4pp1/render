#include "stdafx.h"
#pragma once

#include "Feature/PostProcess/PostProcess.h"

class Device;
class FullScreenEffect;
class ConstantBuffer;
class TextureSampler;
class Texture;

class AntiAlias : public PostProcess
{
public:
    AntiAlias(Device* device, Texture* normals);
    ~AntiAlias();

    virtual const char* GetName() const { return "AntiAlias"; }
    virtual void Render(Device* device, Texture* source, Texture* target);

private:
    Texture* m_normals;

    struct AntiAliasConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    FullScreenEffect* m_effect;
    ConstantBuffer* m_antiAliasConstantBuffer;
    TextureSampler* m_antiAliasTextureSampler;

    bool m_enabled;
};