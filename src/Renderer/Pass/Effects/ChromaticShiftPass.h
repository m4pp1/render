#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class ChromaticShiftPass : public Pass
{
public:
    ChromaticShiftPass(Device* device);

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void Attach(Device* device) { UpdateScreenSize(device); }
    void Update(const TemplateData& templateData);

private:
    void UpdateScreenSize(Device* device);

    struct VertConstantBufferData
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct FragConstantBufferData
    {
        DirectX::XMFLOAT2   m_bulge;
    };

    VertConstantBufferData m_vertCB;
    FragConstantBufferData m_fragCB;

    UniformData m_vertUB;
    UniformData m_fragUB;
};
