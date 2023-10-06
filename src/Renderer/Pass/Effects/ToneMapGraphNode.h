#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Base/GraphNode.h"

class Texture;

class ToneMapGraphNode : public GraphNode
{
public:
    ToneMapGraphNode();

protected:
    const bool DummyPass = false;

    void Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    void Update(const TemplateData& templateData) override;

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
