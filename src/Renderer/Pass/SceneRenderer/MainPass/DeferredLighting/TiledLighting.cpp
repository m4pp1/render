// modern deferred lighting: 
// - build a low res 2d tile array, gather lights used in each tile (currently cpu, could be compute)
// - renders a single pass

#include "stdafx.h"
#include "TiledLighting.h"
#include "RenderAPI/Core/Light/SphereClipping.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceTimer.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
#include "System/Timer.h"
#include "System/Log.h"

// interim until i figure out what's going on here
#define HACK_MINIMAL_TILES

//#define DEBUG_LOG_TIMER

TiledLighting::TiledLighting(const char* sceneName)
    : m_sceneName(sceneName)
{
    char bufferName[256];
    sprintf(bufferName, "%s-tiles", sceneName);
    m_tilesName = bufferName;

    m_lightDataUB.Init("g_LightIndex", &m_lightData, sizeof(m_lightData));

    m_lightIndexSB.m_bufferName = "m_index";
    m_lightIndexSB.m_data = m_lightIndex;
    m_lightIndexSB.m_structSize = sizeof(int);
    m_lightIndexSB.m_numStructs = MaxLightIndex;

    m_lightSB.m_bufferName = "m_light";
    m_lightSB.m_data = m_light;
    m_lightSB.m_structSize = sizeof(DeviceLight);
    m_lightSB.m_numStructs = MaxLights;
}

void TiledLighting::AddEarlyPassSetup(GraphBuilder2::Builder& builder, const int preCallbackID)
{
    const unsigned int PixelsPerTile = 64;

#ifdef HACK_MINIMAL_TILES
    m_tilesX = m_tilesY = 8;
#else
    m_tilesX = (templateData.m_width + (PixelsPerTile - 1)) / PixelsPerTile;
    m_tilesY = (templateData.m_height + (PixelsPerTile - 1)) / PixelsPerTile;
#endif

    GraphBuilder2::Builder::OutputScale outputScale;
    outputScale.m_fromBuilderParams = false;
    outputScale.m_sizeX = m_tilesX;
    outputScale.m_sizeY = m_tilesY;
    outputScale.m_sizeZ = m_tilesZ;
    m_hTile = builder.CreateCPUOutput(m_tilesName.c_str(), DeviceRenderTargetFormat_RG_U16_Linear, &outputScale);

    GraphBuilder2::PassSetup setup(builder);
    #ifdef ALLOW_GRAPH_BUILDER_2_SIZE // >> TODO: kill this interface. the scales aren't being used anyway :P
    setup.SetSize(m_tilesX, m_tilesY); // TODO: m_depth as optional third param?
    setup.m_depth = m_tilesZ;
    #endif // <<
    setup.m_callbackID = preCallbackID;
    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(m_hTile, GraphBuilder::LoadOp_DontCare));

    char passName[256];
    sprintf(passName, "%s-tiles", m_sceneName.c_str());
    builder.AddPass(passName, setup);
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void TiledLighting::AddEarlyPassSetup(const char* sceneName, const GraphNode::TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups, const int preCallbackID)
{
    char passName[256];

    {
        const unsigned int PixelsPerTile = 64;

#ifdef HACK_MINIMAL_TILES
        m_tilesX = m_tilesY = 8;
#else
        m_tilesX = (templateData.m_width + (PixelsPerTile - 1)) / PixelsPerTile;
        m_tilesY = (templateData.m_height + (PixelsPerTile - 1)) / PixelsPerTile;
#endif

        sprintf(passName, "%s-tiles", sceneName);
        GraphBuilder::PassSetup passSetup(templateData, passName);
        passSetup.SetSize(m_tilesX, m_tilesY);
        passSetup.SetDepth(m_tilesZ);
        passSetup.AddCPUOutput(m_tilesName.c_str(), DeviceRenderTargetFormat_RG_U16_Linear);
        passSetup.SetRenderCallback(preCallbackID);
        passSetups.push_back(passSetup);
    }
}
#endif

void TiledLighting::AddMainPassSetups(const DeferredPassSetupData& data, GraphBuilder2::Builder& builder)
{
#if 0 // data should really be handles instead
    char posOutName[256];
    sprintf(posOutName, "%s-posout", m_sceneName.c_str());

    GraphBuilder2::ResourceHandle hDiffuse = builder.FindResourceByName(data.m_diffuseName);
    GraphBuilder2::ResourceHandle hSpecular = builder.FindResourceByName(data.m_specularName);
    GraphBuilder2::ResourceHandle hNormal = builder.FindResourceByName(data.m_normalName);
    GraphBuilder2::ResourceHandle hTile = builder.FindResourceByName(m_tilesName.c_str());
    GraphBuilder2::ResourceHandle hDepth = builder.FindResourceByName(data.m_depthName); // TODO: see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/
    GraphBuilder2::ResourceHandle hPosition = builder.FindResourceByName(posOutName); // only set "if (data.m_debugWritePosBuffer)"
    GraphBuilder2::ResourceHandle hOutput = builder.FindResourceByName(data.m_outputName);
#endif

    TextureSamplerSetup noInterpolateSamplerSetup;
    noInterpolateSamplerSetup.m_interpolate = false;

    GraphBuilder2::PassSetup setup(builder);

    if (data.m_shadowCallback)
        data.m_shadowCallback->ApplyToSubPassSetupAndVariant(builder, setup, *data.m_applyPassPipelineStateVariant);

    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_diffuseTexture", data.m_hDiffuse, ShaderType_Frag));
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_specularTexture", data.m_hSpecular, ShaderType_Frag));
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_normalTexture", data.m_hNormal, ShaderType_Frag));

    GraphBuilder2::PassSetup::InputRef tileInput("g_tileTexture", m_hTile, ShaderType_Frag);
    tileInput.m_viewData.m_numMips = -1; // same as mipLevel=-1 ?
    tileInput.m_samplerSetup = &noInterpolateSamplerSetup;
    setup.AddInput(tileInput);

    GraphBuilder2::PassSetup::InputRef depthInput("g_depthTexture", data.m_hDepth, ShaderType_Frag);
    depthInput.m_aspect = GraphBuilder2::PassSetup::Aspect::Depth;
    setup.AddInput(depthInput);

    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hOutput, GraphBuilder::LoadOp_Load));
    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hDepth, GraphBuilder::LoadOp_Load));
    setup.m_depthWrite = false;
    setup.m_stencilTest = GraphBuilder::StencilTest_IfSet;

    if (data.m_debugWritePosBuffer)
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(data.m_hPosition, GraphBuilder::LoadOp_Load));

    setup.SetVertShader("DeferredLightingVertex.hlsl");
    std::string defines = "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING,TILED_LIGHTING";
    GraphBuilder::FragShaderData shaderData("DeferredLightingPixel.hlsl", &m_lightDataUB, defines.c_str());
    shaderData.m_storageData.push_back(&m_lightIndexSB);
    shaderData.m_storageData.push_back(&m_lightSB);
    setup.SetFragShader(shaderData); // cbLighting is set by default?

    // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
    setup.m_pipelineStateVariant = data.m_applyPassPipelineStateVariant; // we *could* do this manually

    char passName[256];
    sprintf(passName, "%s-applyLight", m_sceneName.c_str());
    builder.AddPass(passName, setup);
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void TiledLighting::AddMainPassSetups(const char* sceneName, const DeferredPassSetupData& data, const GraphNode::TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    char passName[256];

    {
        sprintf(passName, "%s-applyLight", sceneName);

        // (kinda) vulkan hack for VUID-vkCmdDraw-magFilter-04553
        // - explicitly disable interpolation
        // - tiles texture is format DeviceRenderTargetFormat_RG_U16_Linear
        // - reading with (default) interpolation will use magFilter==VK_FILTER_LINEAR 
        //   this complains, as the 'format features' of that format don't support VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT
        // possibly we could catch this before validation, but strictly samplers don't need to know about their texture
        TextureSamplerSetup noInterpolateSamplerSetup;
        noInterpolateSamplerSetup.m_interpolate = false;

        GraphBuilder::PassSetup passSetup(templateData, passName);
        passSetup.AddFragColourPassInput("g_diffuseTexture", data.m_diffuseName);
        passSetup.AddFragColourPassInput("g_specularTexture", data.m_specularName);
        passSetup.AddFragColourPassInput("g_normalTexture", data.m_normalName);
        passSetup.AddFragColourPassInput("g_tileTexture", m_tilesName.c_str(), -1U, 0, &noInterpolateSamplerSetup);
        passSetup.AddFragDepthPassInput("g_depthTexture", data.m_depthName); // TODO: see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/

        if (data.m_shadowCallback)
            data.m_shadowCallback->ApplyToSubPassSetupAndVariant(passSetup, *data.m_applyPassPipelineStateVariant);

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
        std::string defines = "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING,TILED_LIGHTING";
        GraphBuilder::FragShaderData shaderData("DeferredLightingPixel.hlsl", &m_lightDataUB, defines.c_str());
        shaderData.m_storageData.push_back(&m_lightIndexSB);
        shaderData.m_storageData.push_back(&m_lightSB);
        passSetup.SetFragShader(shaderData); // cbLighting is set by default?

        // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
        passSetup.SetPipelineStateVariant(*data.m_applyPassPipelineStateVariant); // we *could* do this manually
        passSetups.push_back(passSetup);
    }
}
#endif

void TiledLighting::Render(Device* device, const GraphNode::RenderData& renderData, const Light* lights, const size_t numLights)
{
    Timer timer;

    FillTiles(device, renderData, lights, numLights);

    float time = timer.Update();
    FrameStatsHelper::Get().SetFillTilesTime(time);
#ifdef DEBUG_LOG_TIMER
    Log("FillTiles() %dx%dx%d %d ms\n", m_tilesX, m_tilesY, m_tilesZ, (int)(time * 1000.0f));
#endif
}

// TODO: clearly this could benefit from being split up
void TiledLighting::FillTiles(Device* device, const GraphNode::RenderData& renderData, const Light* lights, const size_t numLights)
{
    Texture* tilesTexture = renderData.m_outputs[0].m_texture;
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
    for (size_t i = 0; i < numLights; ++i)
    {
        const Light& srcLight = lights[i];

        if (srcLight.m_isPoint) // #TiledMissingDirectionalSupport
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

    uint expectedRowPitch = tilesTexture->GetWidth() * sizeof(unsigned short) * 2;
    uint rowPitch, depthPitch;
    unsigned short* buffer = (unsigned short*)device->Map(tilesTexture, 0, false, true, &rowPitch, &depthPitch);
    uint rowSkip = (rowPitch - expectedRowPitch) / sizeof(unsigned short);
    grid.FillBuffers(buffer, lightIndex, m_lightData, rowSkip);
    device->Unmap(tilesTexture, 0);

    m_lightDataUB.m_dirty = m_lightIndexSB.m_dirty = m_lightSB.m_dirty = true;
}
