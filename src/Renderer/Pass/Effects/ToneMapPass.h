#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class Texture;

class ToneMapPass : public Pass
{
public:
    ToneMapPass();

protected:
    const bool DummyPass = false;

    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override;
    void Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions) override;

private:
    std::string AddReduceSubPasses(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void AddOneShotLastLowerstSubPass(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups, const std::string& lastPassName);
    void AddAdaptSubPass(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups, const std::string& lastPassName);
    void AddToneMapSubPass(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void AddUpdateLastLowestSubPass(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void AddDebugSubPass(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);

private:
    // pre/post
    std::vector<Texture*>   m_staging;

    // reduce
    struct ReduceVert4
    {
        Vertex v[4];
    };

    std::vector<ReduceVert4> m_reduceVert4;

    // adapt
    struct AdaptedLumFragCB
    {
        float       m_dt;
        float       m_tau;
    } m_adaptedLumFragCB;
    UniformData m_adaptedLumFragUB;

    // apply
    struct ApplyFragCB
    {
        float       m_maxLum;
        float       m_lumContribution;
        // STEVEM
        float       m_a;
        float       m_b;
        float       m_c;
        float       m_d;
        // extra HABLE values
        float       m_e;
        float       m_f;
        float       m_exposureBias;
        float       m_w;
    } m_applyFragCB;
    UniformData m_applyFragUB;

    // tweakables
    float m_tau; // luminance adaption rate << TODO: surely we might as well just use the cb verion instead?
};
