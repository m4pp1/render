#include "stdafx.h"
#include "Renderer/PostProcess/Scene/DeferredScenePostProcess.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/StructuredBuffer.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h" // aside: are VertexShader and PixelShader now obsolete?
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/SphereClipping.h"
#include "RenderAPI/DeviceOptions.h"
#include "RenderAPI/Device.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "Renderer/View/ViewLighting.h"
#include "Renderer/Scene/SceneFlags.h"

#ifdef VULKAN
    #define VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
#endif

// enabled:  use single pass tiled lighting
// disabled: use legacy mesh with 2 stencil passes per light deferred lighting
#define ENABLE_TILED_LIGHTING

#ifdef ENABLE_TILED_LIGHTING
#else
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

const DirectX::XMFLOAT3 s_quadVertexBuffer[4] =
{
    DirectX::XMFLOAT3(-1, -1, 0),
    DirectX::XMFLOAT3(-1,  1, 0),
    DirectX::XMFLOAT3(1, -1, 0),
    DirectX::XMFLOAT3(1,  1, 0),
};
#endif

DeferredScenePostProcess::DeferredScenePostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox)
    : ScenePostProcess(sceneName, format, downscale, depthName, hasSkyBox, SceneFlags_IsDeferredPass)
{
    char bufferName[256];

    sprintf_s(bufferName, "%s-diffuse", sceneName);
    m_diffuseName = bufferName;

    sprintf_s(bufferName, "%s-specular", sceneName);
    m_specularName = bufferName;

    sprintf_s(bufferName, "%s-normal", sceneName);
    m_normalName = bufferName;

    sprintf_s(bufferName, "%s-pos", sceneName);
    m_positionName = bufferName;

    sprintf_s(bufferName, "%s-lit", sceneName);
    m_outputName = bufferName;

    sprintf_s(bufferName, "%s-tiles", sceneName);
    m_tilesName = bufferName;

    ShaderDefineVector genericDefines;
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING", "1");
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1"); // ideally would have only defined this if LIGHTING also defined, but too fidly, so code will need to ifdef both
    #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
    #endif

    m_stencilWritePipelineStateVariant.m_setStencilWrite = true;
    m_mainPassPipelineStateVariant.m_additionalDefines[ShaderType_Frag] = genericDefines;
    m_applyPassPipelineStateVariant.m_additionalDefines[ShaderType_Frag] = genericDefines;

    m_lightingConfig[LightingConfigID_Dir].AddDirLight();
    m_lightingConfig[LightingConfigID_Pos].AddPointLight();

    m_lightDataUB.Init("g_LightIndex", &m_lightData, sizeof(m_lightData));

#ifdef ENABLE_TILED_LIGHTING
    m_lightIndexSB.m_bufferName = "m_index";
    m_lightIndexSB.m_data = m_lightIndex;
    m_lightIndexSB.m_structSize = sizeof(int);
    m_lightIndexSB.m_numStructs = MaxLightIndex;

    m_lightSB.m_bufferName = "m_light";
    m_lightSB.m_data = m_light;
    m_lightSB.m_structSize = sizeof(DeviceLight);
    m_lightSB.m_numStructs = MaxLights;
#endif
}

DeferredScenePostProcess::~DeferredScenePostProcess()
{
}

void DeferredScenePostProcess::SetupGenericOutputPass(PassSetup& passSetup) const
{
    passSetup.AddColourOutput(m_diffuseName.c_str());
    passSetup.AddColourOutput(m_specularName.c_str());
    passSetup.AddColourOutput(m_normalName.c_str());
    passSetup.AddColourOutput(m_positionName.c_str());
    passSetup.AddDepthOutput(m_depthName);
    passSetup.ReduceSize(m_downscale);
}

void DeferredScenePostProcess::GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    char passName[256];

    #ifdef ENABLE_TILED_LIGHTING
    {
        const unsigned int PixelsPerTile = 64;

        m_tilesX = (templateData.m_width  + (PixelsPerTile - 1)) / PixelsPerTile;
        m_tilesY = (templateData.m_height + (PixelsPerTile - 1)) / PixelsPerTile;

        sprintf_s(passName, "%s-tiles", GetName());
        PassSetup passSetup(templateData, passName);
        passSetup.SetSize(m_tilesX, m_tilesY);
        passSetup.SetDepth(m_tilesZ);
        passSetup.AddCPUOutput(m_tilesName.c_str(), DeviceRenderTargetFormat_RG_U16_Linear);
        passSetup.SetRenderCallback(Callback_FillTiles);
        passSetups.push_back(passSetup);
    }
    #endif

    {
        sprintf_s(passName, "%s-skybox", GetName());

        PassSetup passSetup(templateData, passName);
        SetupGenericOutputPass(passSetup);
        passSetup.SetRenderCallback(Callback_SkyBox);
        if (!m_hasSkyBox)
            passSetup.SetOutputLoadOp(PostProcess::LoadOp_Clear);
        passSetups.push_back(passSetup);
    }

    {
        sprintf_s(passName, "%s-opqaue", GetName());

        PassSetup passSetup(templateData, passName);
        SetupGenericOutputPass(passSetup);
        passSetup.SetRenderCallback(Callback_Opaque);
        passSetup.SetOutputLoadOp(PostProcess::LoadOp_Load);
        passSetups.push_back(passSetup);
    }

    {
        sprintf_s(passName, "%s-applyLightGlobal", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddFragColourPassInput("g_diffuseTexture", m_diffuseName.c_str());
        passSetup.AddFragColourPassInput("g_specularTexture", m_specularName.c_str());
        passSetup.AddFragColourPassInput("g_normalTexture", m_normalName.c_str());
        #ifdef ENABLE_TILED_LIGHTING
        passSetup.AddFragColourPassInput("g_tileTexture", m_tilesName.c_str());
        #endif
        passSetup.AddFragDepthPassInput("g_depthTexture", m_depthName); // TODO: see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/

        passSetup.AddColourOutput(m_outputName.c_str());
        passSetup.AddDepthOutput(m_depthName); // note: depth bound as input and output

        char posOutName[256];
        sprintf_s(posOutName, "%s-posout", GetName()); // DEFERRED_LIGHTING_DEBUG_POS_BUFFER (nb. which is set globally currently)
        passSetup.AddColourOutput(posOutName);

        passSetup.SetVertShader("DeferredLightingVertex.hlsl");
        #ifdef ENABLE_TILED_LIGHTING
        PostProcess::ShaderData shaderData("DeferredLightingPixel.hlsl", &m_lightDataUB, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING,TILED_LIGHTING");
        shaderData.m_storageData.push_back(&m_lightIndexSB);
        shaderData.m_storageData.push_back(&m_lightSB);
        passSetup.SetFragShader(shaderData); // cbLighting is set by default?
        #else
        passSetup.SetFragShader(ShaderData("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING")); // cbLighting is set by default?
        #endif
        // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
        passSetup.SetPipelineStateVariant(m_applyPassPipelineStateVariant); // we *could* do this manually
        passSetups.push_back(passSetup);
    }

    // TODO: apply deferred light pass (likely we'll move the above to a helper and reuse lots). nb. needs to be additive, for example
#ifdef ENABLE_TILED_LIGHTING
    // TODO: we don't need this pass for tiled lighting, tbh this #if is a hack atm
#else
    {
        sprintf_s(passName, "%s-applyLightCustom", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddFragColourPassInput("g_diffuseTexture", m_diffuseName.c_str());
        passSetup.AddFragColourPassInput("g_specularTexture", m_specularName.c_str());
        passSetup.AddFragColourPassInput("g_normalTexture", m_normalName.c_str());
        passSetup.AddFragDepthPassInput("g_depthTexture", m_depthName);

        // >> we won't use the pipeline this creates, but since adding reflection support we a shader to get some binding indexes from
        passSetup.SetVertShader("DeferredLightingVertex.hlsl");
        passSetup.SetFragShader(ShaderData("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING"));
        // <<

        passSetup.AddColourOutput(m_outputName.c_str(), BlendMode_Add); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        passSetup.AddDepthOutput(m_depthName); // note: depth bound as input and output

        passSetup.SetRenderCallback(Callback_StencilLighting);
        passSetups.push_back(passSetup);
    }
#endif

    {
        sprintf_s(passName, "%s-transparent", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddColourOutput(m_outputName.c_str(), BlendMode_Add); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        passSetup.AddDepthOutput(m_depthName);
        passSetup.SetRenderCallback(Callback_Transparent);
        passSetup.SetOutputLoadOp(PostProcess::LoadOp_Load);
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }
}

void DeferredScenePostProcess::Attach(Device* device)
{
#ifdef ENABLE_TILED_LIGHTING
#else
    // shaders
    std::shared_ptr<ShaderCode> vertShaderCode[num_PipeID];
    std::shared_ptr<ShaderCode> fragShaderCode[num_PipeID];

    for (int i = 0; i < num_PipeID; ++i)
    {
        ShaderCodeSetup vertSetup(ShaderType_Vert, "DeferredLightingVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "DeferredLightingPixel.hlsl");
        LightingConfigID lightingConfigID = (i == PipeID_DirQuad) ? LightingConfigID_Dir : LightingConfigID_Pos;

        if (i == PipeID_PosMesh)
        {
            vertSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
            fragSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
        }

        fragSetup.AddCommaDelimitedDefinesString("DEFERRED_LIGHTING");
        fragSetup.AddCommaDelimitedDefinesString("LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING");

#ifdef VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
        vertSetup.AddCommaDelimitedDefinesString("VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS");
        fragSetup.AddCommaDelimitedDefinesString("VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS");
#endif

        vertShaderCode[i] = std::unique_ptr<ShaderCode>(device->Compile(vertSetup, &m_lightingConfig[lightingConfigID]));
        fragShaderCode[i] = std::unique_ptr<ShaderCode>(device->Compile(fragSetup, &m_lightingConfig[lightingConfigID]));
    }

    // layout
    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertShaderCode[0].get()));
    assert(layout->GetStructSize() == sizeof(DirectX::XMFLOAT3));

    // vertex buffers
    for (size_t i = 0; i < num_VBID; ++i)
    {
        VB& vb = m_VB[i];

        switch ((VBID)i)
        {
        case VBID_Quad:
            vb.m_numVertices = ARRAY_SIZE(s_quadVertexBuffer);
            vb.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), s_quadVertexBuffer, sizeof(DirectX::XMFLOAT3), ARRAY_SIZE(s_quadVertexBuffer), layout.get(), false);
            break;
        case VBID_Regular:
        case VBID_Huge:
            {
                int subdiv = (i == VBID_Huge) ? HugeLightSubDiv : LightSubdiv;
                size_t numBytesPerVertex;
                float* vertices = UnitSphere::CreateSphereVertices(subdiv, subdiv, false, vb.m_numVertices, false, numBytesPerVertex);

                vb.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), vertices, (UINT)numBytesPerVertex, (UINT)vb.m_numVertices, layout.get(), false);

                delete[] vertices;
            }
        }
    }

    // pipelines
    for (int i = 0; i < num_PipeID; ++i)
    {
        PipelineStateSetup pipelineSetup(vertShaderCode[i], fragShaderCode[i], layout, DeviceTopology_TriStrip);

        if (i == PipeID_PosMesh)
        {
            pipelineSetup.m_rasterisation.m_cullMode = CullMode_Back; // cull back faces (ie. draw front faces)
            pipelineSetup.m_depthStencil.m_lightPass1 = true;
            pipelineSetup.m_defaultBlend.WriteMask = 0;
            m_pipe[i][0] = device->CreatePipelineState(ResourceName("LightPipelinePass0"), pipelineSetup);

            pipelineSetup.m_rasterisation.m_cullMode = CullMode_Front; // cull front faces (ie. draw back faces)
            pipelineSetup.m_depthStencil.m_lightPass1 = false;
            pipelineSetup.m_depthStencil.m_lightPass2 = true;
            pipelineSetup.m_defaultBlend.WriteMask = 0x0f;
            pipelineSetup.m_defaultBlend.AdditiveBlend = true;
            m_pipe[i][1] = device->CreatePipelineState(ResourceName("LightPipelinePass1"), pipelineSetup);
        }
        else
        {
            pipelineSetup.m_defaultBlend.AdditiveBlend = true;
            pipelineSetup.m_depthStencil.m_depthWrite = false;
            pipelineSetup.m_depthStencil.m_stencilTest = true;
            m_pipe[i][0] = device->CreatePipelineState(ResourceName("LightPipelineQuad"), pipelineSetup);
            m_pipe[i][1] = nullptr;
        }
    }
#endif
}

void DeferredScenePostProcess::Detach()
{
#ifdef ENABLE_TILED_LIGHTING
#else
    for (int pipe = 0; pipe < num_PipeID; ++pipe)
        for (int pass = 0; pass < MaxLightPass; ++pass)
            delete m_pipe[pipe][pass];

    for (size_t i = 0; i < num_VBID; ++i)
        delete m_VB[i].m_vertexBuffer;
#endif
}

void DeferredScenePostProcess::Render(Device* device, const RenderData& renderData)
{
    switch (renderData.m_callbackID)
    {
    case Callback_FillTiles:
        #ifdef ENABLE_TILED_LIGHTING
        CopyDeferredLightsAndSort();
        #endif
        FillTiles(device, renderData);
        break;

    case Callback_SkyBox:
        device->PushPipelineStateVariant(m_mainPassPipelineStateVariant);
        RenderScene(device, SceneRenderPass_SkyBox);

        device->PopPipelineStateVariant();
        break;

    case Callback_Opaque:
        device->PushPipelineStateVariant(m_mainPassPipelineStateVariant);
        device->PushPipelineStateVariant(m_stencilWritePipelineStateVariant);
        RenderScene(device, SceneRenderPass_Opaque);
        device->PopPipelineStateVariant();
        device->PopPipelineStateVariant();
        break;

    case Callback_StencilLighting:
        #ifdef ENABLE_TILED_LIGHTING
        #else
        CopyDeferredLightsAndSort();
        RenderDeferredLights(device, renderData.m_input);
        #endif
        break;

    case Callback_Transparent:
        m_viewLighting->SetGlobalLightsOnDevice(device); // restore the lights corrupted during Callback_Lighting

        RenderScene(device, SceneRenderPass_Transparent);
        break;
    }
}

void DeferredScenePostProcess::FillTiles(Device* device, const RenderData& renderData)
{
    Texture* tilesTexture = renderData.m_outputs[0];
    Camera* camera = device->GetCamera();

    // write all lights to the uniform buffer and fill grid
    ScissorRect viewportRect, scissorRect;
#if 0
    // we can't use this as the current viewport for our reduced texture, not the 'full' viewport
    device->GetViewportRect(viewportRect);
#else
    viewportRect.top = viewportRect.left = 0;
    viewportRect.right = device->GetWidth() - 1;
    viewportRect.bottom = device->GetHeight() - 1;
#endif

    struct Cell 
    {
        Cell() 
        {
            m_lightIndex.reserve(MaxDeferredLights);
        }

        void Add(size_t lightIndex)
        {
            m_lightIndex.push_back(lightIndex);
        }

        const size_t Num() const { return m_lightIndex.size(); }

        std::vector<size_t> m_lightIndex;
    };

    struct Row
    {
        void Init(const int tilesX)
        {
            m_tiles.resize(tilesX);
        }

        std::vector<Cell> m_tiles;
    };

    struct Slice
    {
        void Init(const int tilesX, const int tilesY)
        {
            m_rows.resize(tilesY);

            for (Row& row : m_rows)
                row.Init(tilesX);
        }

        std::vector<Row> m_rows;
    };

    int* lightIndex = m_lightIndex;
    DeviceLight* light = m_light;

    struct Grid
    {
        Grid(const int tilesX, const int tilesY, const int tilesZ)
            : m_numCols(tilesX)
            , m_numRows(tilesY)
            , m_numSlice(tilesZ)
        {
            m_slice.resize(tilesZ);

            for (Slice& slice : m_slice)
                slice.Init(tilesX, tilesY);
        }

        void AddLight(const size_t lightIndex, const Light& srcLight, const Camera* camera)
        {
            TileLightBounds lightBounds;
            CalculateTileLightBounds(m_numCols, m_numRows, m_numSlice, camera, srcLight, lightBounds);

            for (int z = lightBounds.minz; z <= lightBounds.maxz; ++z)
            {
                for (int y = lightBounds.miny; y <= lightBounds.maxy; ++y)
                {
                    for (int x = lightBounds.minx; x <= lightBounds.maxx; ++x)
                    {
                        m_slice[z].m_rows[y].m_tiles[x].Add(lightIndex);
                    }
                }
            }
        }

        void FillBuffers(unsigned short* tilePointers, int* lightIndex, LightData& lightData, const size_t rowSkip)
        {
            size_t currLight = 0, lastLight = 0;

            for (int z = 0; z < m_numSlice; ++z)
            {
                for (int y = 0; y < m_numRows; ++y)
                {
                    for (int x = 0; x < m_numCols; ++x)
                    {
                        const Cell& cell = m_slice[z].m_rows[y].m_tiles[x];

                        #if 1 // hopefully tolerably good at optimising out repetition

                        // find out how many lights from the previous cell match ours
                        size_t numLastLights = currLight - lastLight;
                        size_t numMatched = 0;
                        for (int i = 0; i < std::min(currLight - lastLight, cell.Num()); ++i)
                            if (lightIndex[lastLight + i] == cell.m_lightIndex[i])
                                numMatched++;
                            else
                                break;

                        size_t firstLightToWrite;
                        size_t numLightsToWrite = 0;

                        // if we matched all the lights in the current cell, we have nothing to write
                        if (numMatched == cell.Num())
                        {
                            *tilePointers++ = (unsigned short)lastLight;
                            *tilePointers++ = (unsigned short)cell.Num();
                        }
                        else
                        {
                            size_t writeOffset = currLight;

                            // if we matched all of the lights from the last cell (but potentially we have more lights to write)
                            if (numMatched == numLastLights)
                            {
                                firstLightToWrite = numMatched;
                                numLightsToWrite = cell.Num() - numMatched;

                                *tilePointers++ = (unsigned short)lastLight;
                                *tilePointers++ = (unsigned short)cell.Num();

                                currLight += numLightsToWrite;
                            }
                            // else, write all the lights
                            else
                            {
                                firstLightToWrite = 0;
                                numLightsToWrite = cell.Num();

                                *tilePointers++ = (unsigned short)currLight;
                                *tilePointers++ = (unsigned short)cell.Num();

                                lastLight = currLight;
                                currLight = lastLight + numLightsToWrite;
                            }

                            // write data to index buffer (may overwrite old values, keeps code simpler)
                            assert(writeOffset + numLightsToWrite <= MaxLightIndex);
                            for (size_t i = 0; i < numLightsToWrite; ++i)
                            {
                                lightIndex[writeOffset + i] = (int)cell.m_lightIndex[i + firstLightToWrite];
                            }
                        }

                        #else // write out all the indices all the time

                        *tilePointers++ = (unsigned short)currLight;
                        *tilePointers++ = (unsigned short)cell.Num();

                        assert(currLight + cell.Num() <= MaxLightIndex);
                        for (int i = 0; i < cell.Num(); ++i)
                            lightData.m_index[currLight + i].m_value[0] = (int)cell.m_lightIndex[i];

                        currLight += cell.Num();

                        #endif
                    }

                    tilePointers += rowSkip;
                }
            }
        }

        std::vector<Slice> m_slice;
        int m_numCols, m_numRows, m_numSlice;
    };

    Grid grid(m_tilesX, m_tilesY, m_tilesZ); // this could easily persist and have it's counts reset
    for (size_t i = 0; i < m_numDeferredLights; ++i)
    {
        const Light& srcLight = m_deferredLights[i];

        grid.AddLight(i, srcLight, camera);

        // setup target light and calculate screen-space scissor rect
        light[i].Init(srcLight, device->GetCamera(), viewportRect, scissorRect);
    }

    // https://github.com/Angelo1211/HybridRenderingEngine/blob/6ba388aed114882d6329a34ab6859119d304294f/src/renderManager.cpp
    // "Basically reduced a log function into a simple multiplication an addition by pre-calculating these"
    float zFar = camera->GetZFar();
    float zNear = camera->GetZNear();
    //m_lightData.m_zScale =  (float)m_tilesZ / std::log2f(zFar / zNear);
    //m_lightData.m_zBias = -((float)m_tilesZ * std::log2f(zNear) / std::log2f(zFar / zNear));
    m_lightData.m_zNear = zNear;
    m_lightData.m_zFar = zFar;

    UINT expectedRowPitch = tilesTexture->GetWidth() * sizeof(unsigned short) * 2;
    UINT rowPitch, depthPitch;
    unsigned short* buffer = (unsigned short*)device->Map(tilesTexture, 0, false, true, &rowPitch, &depthPitch);
    UINT rowSkip = (rowPitch - expectedRowPitch) / sizeof(unsigned short);
    grid.FillBuffers(buffer, lightIndex, m_lightData, rowSkip);
    device->Unmap(tilesTexture, 0);

    m_lightDataUB.m_dirty = m_lightIndexSB.m_dirty = m_lightSB.m_dirty = true;
}

void DeferredScenePostProcess::CopyDeferredLightsAndSort()
{
    // get lights from ViewLighting
    size_t numLights;
    const Light* lights = m_viewLighting->GetDeferredLights(numLights);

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

void DeferredScenePostProcess::RenderDeferredLights(Device* device, Material* material)
{
#ifdef ENABLE_TILED_LIGHTING
#else
    VBID lastvbid = num_VBID;
    int numSwaps = 0;
    bool hasSetPipeline = false;

    // run through the lights
    const Light* currLight = &m_deferredLights[0];
    const Light* tailLight = &m_deferredLights[m_numDeferredLights];
    for (; currLight < tailLight; ++currLight)
    {
        // set position (clearly some confusion here ;P)
        float scale = currLight->m_radius * LightRadiusMultiplier;
        DirectX::XMMATRIX sphereMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
        sphereMatrix *= DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3((const DirectX::XMFLOAT3*) & currLight->m_vector));

        #ifdef VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
        #else
        ObjectRenderData objectRenderData(sphereMatrix);
        device->SetObjectRenderData(objectRenderData);

        // lighting config
        const LightingConfig& lightingConfig = m_lightingConfig[currLight->m_isPoint ? LightingConfigID_Pos : LightingConfigID_Dir];

        device->SetGlobalLights(DirectX::XMFLOAT3(0, 0, 0), currLight, 1, &lightingConfig, OptimiseLightScissor);
        #endif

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

            if (!hasSetPipeline)
            {
                device->SetMaterial(material);
                hasSetPipeline = true;
            }

            #ifdef VULKAN_USE_SINGLE_LIGHT_PUSH_CONSTANTS
            device->SetSingleLightPushConstants(*currLight, sphereMatrix);
            #endif

            device->Draw((UINT)vb.m_numVertices, 0);
        }
    }

    assertm(numSwaps < num_sortID, "sorting failed to minimise number of VBID swaps");
#endif
}
