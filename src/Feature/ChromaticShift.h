#include "stdafx.h"
#pragma once

#include "Feature/PostProcess.h"

class Device;
class Texture;
class FullScreenEffect;
class TextureSampler;
class ConstantBuffer;

class ChromaticShift : public PostProcess
{
public:
    ChromaticShift(Device* device);
    ~ChromaticShift();

    virtual const char* GetName() const { return "ChromaticShift"; }
    virtual void Render(Device* device, Texture* in, Texture* out);

private:
    struct ConstantBufferData
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    FullScreenEffect* m_effect;
    ConstantBuffer* m_constantBuffer;
    TextureSampler* m_textureSampler;
};
