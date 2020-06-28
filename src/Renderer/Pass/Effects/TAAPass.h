#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class View;

class TAAPass : public Pass
{
public:
    static const bool VelocityU8 = true;

    TAAPass(View* view);

protected:
    static const int downScale = 4;

    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override;
    void Attach(Device* device) override;
    void Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions) override;

private:
    struct FragConstantBufferData
    {
        float   m_blurMaxSpeed;
        float   m_jitterMaxDist;
    };

    View* m_view;
    uint32_t m_frame;
    bool m_evenFrame, m_oddFrame;

    UniformData m_UB;
    FragConstantBufferData m_CB;
};
