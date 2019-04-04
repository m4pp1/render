#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/PostProcess/PostProcess.h"

class BloomPostProcess : public PostProcess
{
public:
    BloomPostProcess();

protected:
    static const int downScale = 4;

    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void Update(const TemplateData& templateData);

private:
    struct BlurVertConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct BlurFragConstantBuffer
    {
        DirectX::XMFLOAT3   m_mask; // hack. on the second pass, i think reading from a .r only texture will give .gb=0. i need to fake this << TODO: redundant, kill me
        float               m_multiplier;
    };

    enum BlurPass
    {
        BlurPass_H,
        BlurPass_V,

        num_BlurPass
    };

    BlurVertConstantBuffer m_blurVertCB[num_BlurPass];
    BlurFragConstantBuffer m_blurFragCB[num_BlurPass];

    UniformData m_blurVertUB[num_BlurPass];
    UniformData m_blurFragUB[num_BlurPass];
};
