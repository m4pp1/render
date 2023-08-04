#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class ChromaticShiftPass : public GraphNode
{
public:
    ChromaticShiftPass();

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override;
    void Update(const TemplateData& templateData) override;

private:
    struct FragConstantBufferData
    {
        glm::vec2           m_bulge;
    };

    FragConstantBufferData m_fragCB;
    UniformData m_fragUB;
};
