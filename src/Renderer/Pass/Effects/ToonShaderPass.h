#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class ToonShaderPass : public Pass
{
public:
    ToonShaderPass(Device* device);

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void Attach(Device* device) { UpdateScreenSize(device); }
    void Update(const TemplateData& templateData);

private:
    void UpdateScreenSize(Device* device);

    static const char*      g_randomTextureFilename;

    struct OutlineConstantBuffer
    {
        glm::vec2           m_pixelSize;    // TODO: probably this should be a in a global cbuffer
        float               m_normalMult;
        float               m_depthMult;
        float               m_outlineThreshold;
    };

    OutlineConstantBuffer   m_outlineCB;
    UniformData             m_outlineUB;
};
