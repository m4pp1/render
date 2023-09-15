// legacy deferred lighting: 
// - render sphere mesh with 2 stencil passes per light
// - similar to common stencil shadow implementations
// - this has become unfashionable due to the volume of state changes required

#include "stdafx.h"
#include "StencilLighting.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Device.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
#include "Maths/MiscGLM.h"

// use scissor rects, mostly helps when OptimiseLightStencilMesh disabled
// output looks weird in renderdoc, but if we hack the fragment shader we can see the scissor is working
const bool OptimiseLightScissor = true;

// use two pass stencil render: this means we only run the fragment shader for pixels within z range of the light
// when disabled we draw a fullscreen quad and run the lighting for all fragments
const bool OptimiseLightStencilMesh = true;

// if this is too low, then the lighting will get cut off at the edge this 
// low poly sphere we'll use for stencilling, 20 looked good. 16 is probably a bit conservative but looks about okay
const unsigned int LightSubdiv = 12;
const unsigned int HugeLightSubDiv = 32;

// this means we draw the light stencil slightly too large, 
// but hopefully accounts for the inaccuracies of a lower poly sphere.
// the higher the value, the more redundant pixels we shade, but we lower our vertex shader hit
const float LightRadiusMultiplier = 1.1f;

const glm::vec3 StencilLighting::s_quadVertexBuffer[4] =
{
    glm::vec3(-1, -1, 0),
    glm::vec3(-1,  1, 0),
    glm::vec3( 1, -1, 0),
    glm::vec3( 1,  1, 0),
};

StencilLighting::StencilLighting()
{
    m_lightingConfig[LightingConfigID_Dir].AddDirLight();
    m_lightingConfig[LightingConfigID_Pos].AddPointLight();
}

void StencilLighting::AddMainPassSetups(const char* sceneName, const DeferredPassSetupData& data, GraphBuilder2::Builder& builder, const int postCallbackID)
{
    char passName[256];

    {
        GraphBuilder2::PassSetup setup(builder);

        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_diffuseTexture", data.m_hDiffuse, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_specularTexture", data.m_hSpecular, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_normalTexture", data.m_hNormal, ShaderType_Frag));

        GraphBuilder2::PassSetup::InputRef depthInput("g_depthTexture", data.m_hDepth, ShaderType_Frag);
        depthInput.m_aspect = GraphBuilder2::PassSetup::Aspect::Depth;
        setup.AddInput(depthInput); // TODO: see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/

        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hOutput, GraphBuilder::LoadOp_Load));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hDepth, GraphBuilder::LoadOp_Load));
        setup.m_depthWrite = false;
        setup.m_stencilTest = GraphBuilder::StencilTest_IfSet;

        if (data.m_debugWritePosBuffer)
            setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hPosition, GraphBuilder::LoadOp_Load));

        setup.SetVertShader("DeferredLightingVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING")); // cbLighting is set by default?

        // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
        setup.m_pipelineStateVariant = data.m_applyPassPipelineStateVariant; // we *could* do this manually

        sprintf(passName, "%s-applyLightGlobal", sceneName);
        builder.AddPass(passName, setup);
    }

    {
        GraphBuilder2::PassSetup setup(builder);

        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_diffuseTexture", data.m_hDiffuse, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_specularTexture", data.m_hSpecular, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_normalTexture", data.m_hNormal, ShaderType_Frag));

        GraphBuilder2::PassSetup::InputRef depthInput("g_depthTexture", data.m_hDepth, ShaderType_Frag);
        depthInput.m_aspect = GraphBuilder2::PassSetup::Aspect::Depth;
        setup.AddInput(depthInput); // TODO: see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/

        // >> we won't use the pipeline this creates, but since adding reflection support we a shader to get some binding indexes from
        setup.SetVertShader("DeferredLightingVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING"));
        // <<

        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hOutput, GraphBuilder::LoadOp_Load, BlendMode_Add)); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hDepth, GraphBuilder::LoadOp_Load));
        setup.m_depthWrite = false;
        setup.m_stencilTest = GraphBuilder::StencilTest_IfSet;
        setup.m_callbackID = postCallbackID;

        sprintf(passName, "%s-applyLightCustom", sceneName);
        builder.AddPass(passName, setup);
    }
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void StencilLighting::AddMainPassSetups(const char* sceneName, const DeferredPassSetupData& data, const GraphNode::TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups, const int postCallbackID)
{
    char passName[256];

    {
        sprintf(passName, "%s-applyLightGlobal", sceneName);

        GraphBuilder::PassSetup passSetup(templateData, passName);
        passSetup.AddFragColourPassInput("g_diffuseTexture", data.m_diffuseName);
        passSetup.AddFragColourPassInput("g_specularTexture", data.m_specularName);
        passSetup.AddFragColourPassInput("g_normalTexture", data.m_normalName);
        passSetup.AddFragDepthPassInput("g_depthTexture", data.m_depthName); // TODO: see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/

        passSetup.AddColourOutput(data.m_outputName, BlendMode_None, GraphBuilder::LoadOp_Load);
        passSetup.AddDepthOutput(data.m_depthName);
        passSetup.SetDepthWrite(false);
        passSetup.SetStencilTest(GraphBuilder::StencilTest_IfSet);

        if (data.m_debugWritePosBuffer)
        {
            char posOutName[256];
            sprintf(posOutName, "%s-posout", sceneName);
            passSetup.AddColourOutput(posOutName);
        }

        passSetup.SetVertShader("DeferredLightingVertex.hlsl");
        passSetup.SetFragShader(GraphBuilder::FragShaderData("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING")); // cbLighting is set by default?

        // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
        passSetup.SetPipelineStateVariant(*data.m_applyPassPipelineStateVariant); // we *could* do this manually
        passSetups.push_back(passSetup);
    }

    {
        sprintf(passName, "%s-applyLightCustom", sceneName);

        GraphBuilder::PassSetup passSetup(templateData, passName);
        passSetup.AddFragColourPassInput("g_diffuseTexture", data.m_diffuseName);
        passSetup.AddFragColourPassInput("g_specularTexture", data.m_specularName);
        passSetup.AddFragColourPassInput("g_normalTexture", data.m_normalName);
        passSetup.AddFragDepthPassInput("g_depthTexture", data.m_depthName);

        // >> we won't use the pipeline this creates, but since adding reflection support we a shader to get some binding indexes from
        passSetup.SetVertShader("DeferredLightingVertex.hlsl");
        passSetup.SetFragShader(GraphBuilder::FragShaderData("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING"));
        // <<

        passSetup.AddColourOutput(data.m_outputName, BlendMode_Add, GraphBuilder::LoadOp_Load); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        passSetup.AddDepthOutput(data.m_depthName);
        passSetup.SetDepthWrite(false);
        passSetup.SetStencilTest(GraphBuilder::StencilTest_IfSet);

        passSetup.SetRenderCallback(postCallbackID);
        passSetups.push_back(passSetup);
    }
}
#endif

void StencilLighting::Attach(Device* device)
{
    // shaders
    std::vector<ShaderCodeSetup> vertShaderSetup;
    std::vector<ShaderCodeSetup> fragShaderSetup;

    for (int i = 0; i < num_PipeID; ++i)
    {
        ShaderCodeSetup vertSetup(ShaderType_Vert, "DeferredLightingVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "DeferredLightingPixel.hlsl");

        if (i == PipeID_PosMesh)
        {
            vertSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
            fragSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
        }

        fragSetup.AddCommaDelimitedDefinesString("DEFERRED_LIGHTING");
        fragSetup.AddCommaDelimitedDefinesString("LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING");

        if (device->SupportsSingleLightPushConstants())
        {
            vertSetup.AddCommaDelimitedDefinesString("VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS");
            fragSetup.AddCommaDelimitedDefinesString("VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS");
        }

        vertShaderSetup.push_back(vertSetup);
        fragShaderSetup.push_back(fragSetup);
    }

    // layout
    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    // vertex buffers
    for (size_t i = 0; i < num_VBID; ++i)
    {
        VB& vb = m_VB[i];

        switch ((VBID)i)
        {
        case VBID_Quad:
            vb.m_numVertices = ARRAY_SIZE(s_quadVertexBuffer);
            vb.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), s_quadVertexBuffer, sizeof(glm::float3), ARRAY_SIZE(s_quadVertexBuffer), layoutSetup, false);
            break;
        case VBID_Regular:
        case VBID_Huge:
            {
                int subdiv = (i == VBID_Huge) ? HugeLightSubDiv : LightSubdiv;
                size_t numBytesPerVertex;
                float* vertices = UnitSphere::CreateSphereVertices(subdiv, subdiv, false, vb.m_numVertices, false, numBytesPerVertex);

                vb.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), vertices, (uint)numBytesPerVertex, (uint)vb.m_numVertices, layoutSetup, false);

                delete[] vertices;
            }
            break;
        case num_VBID:
            assert(false);
            break;
        }
    }

    // pipelines
    for (int i = 0; i < num_PipeID; ++i)
    {
        LightingConfigID lightingConfigID = (i == PipeID_DirQuad) ? LightingConfigID_Dir : LightingConfigID_Pos;
        PipelineStateSetup pipelineSetup(layoutSetup, vertShaderSetup[i], fragShaderSetup[i], DeviceTopology_TriStrip, &m_lightingConfig[lightingConfigID]);

        if (i == PipeID_PosMesh)
        {
            pipelineSetup.m_rasterisation.m_cullMode = CullMode_Back; // cull back faces (ie. draw front faces)
            pipelineSetup.m_depthStencil.m_lightPass1 = true;
            pipelineSetup.m_defaultBlend.m_writeMask = WriteMask_None;
            m_pipe[i][0] = device->CreatePipelineState(ResourceName("LightPipelinePass0"), pipelineSetup);

            pipelineSetup.m_rasterisation.m_cullMode = CullMode_Front; // cull front faces (ie. draw back faces)
            pipelineSetup.m_depthStencil.m_lightPass1 = false;
            pipelineSetup.m_depthStencil.m_lightPass2 = true;
            pipelineSetup.m_defaultBlend.m_writeMask = WriteMask_All;
            pipelineSetup.m_defaultBlend.m_blendMode = BlendMode_Add;
            m_pipe[i][1] = device->CreatePipelineState(ResourceName("LightPipelinePass1"), pipelineSetup);
        }
        else
        {
            pipelineSetup.m_defaultBlend.m_blendMode = BlendMode_Add;
            pipelineSetup.m_depthStencil.m_depthWrite = false;
            pipelineSetup.m_depthStencil.m_stencilTest = true;
            m_pipe[i][0] = device->CreatePipelineState(ResourceName("LightPipelineQuad"), pipelineSetup);
            m_pipe[i][1] = nullptr;
        }
    }
}

void StencilLighting::Render(Device* device, const GraphNode::RenderData& renderData, const Light* lights, const size_t numLights)
{
    CopyDeferredLightsAndSort(lights, numLights);
    RenderDeferredLights(device, renderData.m_input);
}

void StencilLighting::Detach(Device* device)
{
    for (int pipe = 0; pipe < num_PipeID; ++pipe)
        for (int pass = 0; pass < MaxLightPass; ++pass)
            if (m_pipe[pipe][pass])
                device->DestroyPipelineState(m_pipe[pipe][pass]);

    for (size_t i = 0; i < num_VBID; ++i)
        delete m_VB[i].m_vertexBuffer;
}

void StencilLighting::CopyDeferredLightsAndSort(const Light* lights, const size_t numLights)
{
    // copy data in
    size_t numLightsClipped = std::min(numLights, MaxDeferredLights);

    memcpy(m_deferredLights, lights, sizeof(Light) * numLightsClipped);
    m_numDeferredLights = numLightsClipped;

    // sort to reduce amount of data changed in Render() loop
    struct LightTypeSortHelper
    {
        static SortID GetShaderForLight(const Light* light)
        {
            if (light->m_isPoint == false)
                return SortID_Directional;
            else if (light->m_radius < 500.0f)
                return SortID_SmallPoint;
            else
                return SortID_LargePoint;
        }

        static int Compare(const void* p1, const void* p2)
        {
            const Light* l1 = (const Light*)p1;
            const Light* l2 = (const Light*)p2;

            return GetShaderForLight(l2) - GetShaderForLight(l1);
        }
    };
    std::qsort(&m_deferredLights[0], m_numDeferredLights, sizeof(m_deferredLights[0]), LightTypeSortHelper::Compare);
}

void StencilLighting::RenderDeferredLights(Device* device, Material* material)
{
    VBID lastvbid = num_VBID;
    int numSwaps = 0;
    bool hasSetPipeline = false;
    bool supportsSingleLightPushConstants = device->SupportsSingleLightPushConstants();

    // run through the lights
    const Light* currLight = &m_deferredLights[0];
    const Light* tailLight = &m_deferredLights[m_numDeferredLights];
    for (; currLight < tailLight; ++currLight)
    {
        ScopedDebugEvent marker(device, currLight->m_name);

        // set position (clearly some confusion here ;P)
        float scale = currLight->m_radius * LightRadiusMultiplier;
        glm::matrix sphereMatrix = glm::scale(glm::vec3(scale));
        sphereMatrix = glm::mul(sphereMatrix, glm::translate(currLight->m_vector));

        if (supportsSingleLightPushConstants)
        {
            device->SetSingleLightPushConstants(*currLight, sphereMatrix);
        }
        else
        {
            ObjectRenderData objectRenderData(sphereMatrix);
            device->SetObjectRenderData(objectRenderData); // TODO: setting this before pipeline may be a problem on vulkan

            // lighting config
            const LightingConfig& lightingConfig = m_lightingConfig[currLight->m_isPoint ? LightingConfigID_Pos : LightingConfigID_Dir];

            device->SetGlobalLights(glm::vec3(0, 0, 0), currLight, 1, &lightingConfig, OptimiseLightScissor);
        }

        // set vb (clearly, if we sort by type, we can reduce these calls)
        VBID vbid = VBID_Quad;
        if (OptimiseLightStencilMesh && currLight->m_isPoint)
            vbid = (currLight->m_radius < 500.0f) ? VBID_Regular : VBID_Huge;
        else
            vbid = VBID_Quad;
        const VB& vb = m_VB[vbid];

        if (vbid != lastvbid)
        {
            // nb. no index buffer required
            device->SetVertexBuffer(vb.m_vertexBuffer);

            lastvbid = vbid;
            numSwaps++;
        }

        // passes
        PipeID pipe;
        if (OptimiseLightStencilMesh)
            pipe = currLight->m_isPoint ? PipeID_PosMesh : PipeID_DirQuad;
        else
            pipe = currLight->m_isPoint ? PipeID_PosQuad : PipeID_DirQuad;

        size_t numPasses = (pipe == PipeID_PosMesh) ? MaxLightPass : 1;
        for (size_t pass = 0; pass < numPasses; ++pass)
        {
            device->SetPipelineState(m_pipe[pipe][pass]);

            if (!hasSetPipeline && material)
            {
                device->SetMaterial(material);
                hasSetPipeline = true;
            }

            device->Draw((uint)vb.m_numVertices, 0);
        }
    }

    assertm(numSwaps < num_sortID, "sorting failed to minimise number of VBID swaps");
}
