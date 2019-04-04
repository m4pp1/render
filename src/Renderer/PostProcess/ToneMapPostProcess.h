#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/PostProcess/PostProcess.h"

class Texture;

class ToneMapProcess : public PostProcess
{
public:
    ToneMapProcess();

protected:
    const bool DummyPass = false;

    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void Update(const TemplateData& templateData);

private:
    std::string AddReducePasses(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void AddOneShotLastLowerstPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void AddAdaptPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups, const std::string& lastPassName);
    void AddToneMapPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void AddUpdateLastLowestPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups);
    void AddDebugPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups);

private:
    // pre/post
    std::vector<Texture*>   m_staging;

    // reduce
    struct ReduceVert4
    {
        Vertex v[4];
    };

    std::vector<ReduceVert4> m_reduceVert4;

    // oneshot
    struct OneShotDummy
    {
    } m_oneShotDummyCB;
    UniformData m_oneShotDummyUB;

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
