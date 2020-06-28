#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class AntiAliasPass : public Pass
{
public:
    AntiAliasPass();

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override;
    void Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions) override;

private:
    struct FragConstantBufferData
    {
        glm::vec2           m_pixelSize;
        float               m_extraBlur;
    };

    float m_offsetScale;
    FragConstantBufferData m_fragCB;
    UniformData m_fragUB;
};
