#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class ChromaticShiftPass : public Pass
{
public:
    ChromaticShiftPass(Device* device);

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void Update(const TemplateData& templateData);

private:
    struct FragConstantBufferData
    {
        DirectX::XMFLOAT2   m_bulge;
    };

    FragConstantBufferData m_fragCB;
    UniformData m_fragUB;
};
