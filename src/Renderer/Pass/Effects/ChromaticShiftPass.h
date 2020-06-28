#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class ChromaticShiftPass : public Pass
{
public:
    ChromaticShiftPass();

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override;
    void Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions) override;

private:
    struct FragConstantBufferData
    {
        glm::vec2           m_bulge;
    };

    FragConstantBufferData m_fragCB;
    UniformData m_fragUB;
};
