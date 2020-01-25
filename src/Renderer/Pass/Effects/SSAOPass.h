#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class SSAOPass : public Pass
{
public:
    SSAOPass(Device* device, const bool startEnabled);

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void Attach(Device* device) { UpdateScreenSize(device); }
    void Update(const TemplateData& templateData);

private:
    void UpdateScreenSize(Device* device);

    static const char*      g_randomTextureFilename;

    struct PixelConstantBuffer
    {
        DirectX::XMFLOAT2   g_screenSize;
        DirectX::XMFLOAT2   g_randomTextureSize;
        float               g_scale;
        float               g_bias;
        float               g_sampleRadius;
        float               g_intensity;
    };

    PixelConstantBuffer m_pixelCB;
    UniformData         m_pixelUB;
};
