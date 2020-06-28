#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class BloomPass : public Pass
{
public:
    BloomPass();

protected:
    static const int downScale = 4;

    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override;
    void Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions) override;

private:
    struct BlurVertConstantBuffer
    {
        glm::vec2           m_pixelSize;
    };

    struct BlurFragConstantBuffer
    {
        glm::vec3           m_mask; // hack. on the second pass, i think reading from a .r only texture will give .gb=0. i need to fake this << TODO: redundant, kill me
        float               m_multiplier;
    };

    enum BlurSubPass
    {
        BlurSubPass_H,
        BlurSubPass_V,

        num_BlurSubPass
    };

    BlurVertConstantBuffer m_blurVertCB[num_BlurSubPass];
    BlurFragConstantBuffer m_blurFragCB[num_BlurSubPass];

    UniformData m_blurVertUB[num_BlurSubPass];
    UniformData m_blurFragUB[num_BlurSubPass];
};
