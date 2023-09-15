#include "stdafx.h"
#include "Renderer/Pass/Base/GraphPass.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Pass/Pass.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Device.h"

// TODO: fix me properly
// my head isn't working super-well atm, but basically we have a problem on vulkan for the "mainScene-tiles"
// which needs to have an output, so we can map the staging buffer, but in doing that we create a VulkanPass
// but never call it's Begin()/End(), so we don't run any of its transitions.
// when we run applyLight, it is expecting the layout to be write, but it was never transitions so it asserts.
// as a kludge, always Begin/End the passes, but use the equally hacky RenderPassSetup::m_fakePass (remove this too) to 
// avoid actually begin/ending the vuklan pass (which would trash the data).
// really i'm just moving the hack which was in Graph.cpp, which forced Flag_UseRenderPass on regardless,
// but at least tiled lighting should work now
// addendum: global search this define, it's bled into RenderPass
#define USE_FAKE_RENDER_PASSES

const int NumVertex = 4;
GraphNode::Vertex s_quadVertexBuffer[NumVertex] =
{
    { { -1, -1, 0 },{ 0, 1 } },
    { { -1,  1, 0 },{ 0, 0 } },
    { {  1, -1, 0 },{ 1, 1 } },
    { {  1,  1, 0 },{ 1, 0 } },
};

GraphPass::GraphPass(const GraphBuilder::PassSetup& passSetup)
    : m_name(passSetup.m_name)
    //, m_depthStencil(nullptr)
    , m_numAttachmentRefs(0)
    , m_flags(0)
    , m_stencilTest(passSetup.m_stencilTest)
    , m_constVertexData(passSetup.m_constVertexData)
    , m_dynamicVertexData(passSetup.m_dynamicVertexData)
    , m_ownerNode(nullptr)
    , m_pipelineStateVariant(passSetup.m_pipelineStateVariant)
    , m_vertexBuffer(nullptr)
    , m_pipeline(nullptr)
    , m_externalEnabledFlagPtr(nullptr)
    , m_stateHash(0)
    , m_currDynamicData(nullptr)
{
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        m_shaderData[shaderType] = passSetup.m_shaderData[shaderType];

    if (passSetup.m_oneShot)
        m_flags |= Flag_OneShot;

    if (passSetup.m_depthTest)
        m_flags |= Flag_DepthTest;

    if (passSetup.m_depthWrite)
        m_flags |= Flag_DepthWrite;

    if (passSetup.m_stencilClear)
        m_flags |= Flag_StencilClear;

    assertm((m_constVertexData != nullptr) + (m_dynamicVertexData != nullptr) <= 1, "at most one of m_constVertexData and m_dynamicVertexData should be non-null");
}

void GraphPass::Attach(Device* device)
{
    if (m_name == "reflectionScene")
        printf("plop\n");

    // calculate the list of outputs now texture pointers are known
    // - for Pass'es which need to do descriptor writes outside of command buffer building
    // - passing through just the custom samplers is super weird, but given that we're likely a callback pass anyway, we don't have a Pipeline or Material so we didn't create any
    // - using a fixed list here is legit for shadows as they're not going to change (unless you disabled the shadows pass i guess)
    std::vector<Texture*> outputs;
    for (const AttachmentRef* ref : m_outputs)
        outputs.push_back(ref->m_attachment->m_outputTexture);
    m_ownerNode->Attach_SetOutputTextures(device, outputs, m_customSamplerSetups);

    // create shaders, vertex buffers, state
    if (!(m_flags & Flag_IsCallbackPass) || m_shaderData[ShaderType_Vert].HasShader())
    {
        // shaders

        assert(m_shaderData[ShaderType_Vert].HasShader());
        assert(m_shaderData[ShaderType_Frag].HasShader());

        ShaderCodeSetup& vertSetup(m_shaderData[ShaderType_Vert]);
        ShaderCodeSetup& fragSetup(m_shaderData[ShaderType_Frag]);

        // vertex layout

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3); // we actually only use Float2, but this is suitable for water
        if ((!strcmp(m_shaderData[ShaderType_Vert].GetBaseName(), "DeferredLightingVertex.hlsl")) || // DEFERRED_HACK
            (!strcmp(m_shaderData[ShaderType_Vert].GetBaseName(), "CopyVertex.hlsl") && m_shaderData[ShaderType_Vert].HasDefine("NO_UV_WRITE")) )
            layoutSetup.Add(VertexLayoutSetup::Semantic_Padding, 0, VertexLayoutSetup::Format_Float2); // simpler to add some padding, rather than deal with multiple formats
        else
            layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

        // vertex buffer
        char vbName[256];
        sprintf(vbName, "%s-vb", m_name.c_str());
        GraphNode::Vertex* vertexData = s_quadVertexBuffer;
        bool isDynamic = (m_dynamicVertexData && m_dynamicVertexData->m_data);
        if (m_constVertexData)
            vertexData = m_constVertexData;
        if (m_dynamicVertexData)
            vertexData = m_dynamicVertexData->m_data;
        m_vertexBuffer = device->CreateVertexBuffer(ResourceName(vbName), vertexData, (uint)sizeof(GraphNode::Vertex), (uint)NumVertex, layoutSetup, isDynamic);

        // pipeline

        PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_TriStrip);

        if ((m_flags & Flag_DepthWrite)==0)
            pipelineStateSetup.m_depthStencil.m_depthWrite = false;

        if ((m_flags & Flag_DepthTest) == 0)
            pipelineStateSetup.m_depthStencil.m_depthTest = false;

        if (m_flags & Flag_StencilClear)
            pipelineStateSetup.m_depthStencil.m_stencilClear = true;

        switch (m_stencilTest)
        {
            case GraphBuilder::StencilTest_None:
                break;
            case GraphBuilder::StencilTest_IfSet:
                pipelineStateSetup.m_depthStencil.m_stencilTest = true;
                break;
            case GraphBuilder::StencilTest_IfClear:
                pipelineStateSetup.m_depthStencil.m_stencilTest = true;
                pipelineStateSetup.m_depthStencil.m_stencilTestFlipped = true;
                break;
        }

        for (const AttachmentRef* attachmentRef : m_outputs)
        {
            switch (attachmentRef->m_attachment->m_type)
            {
            case GraphBuilder::OutputType::Default:
            case GraphBuilder::OutputType::Present:
                {
                    BlendStateSetup blendState;

                    blendState.m_blendMode = attachmentRef->m_blendMode;

                    pipelineStateSetup.m_perPassBlend.push_back(blendState);
                }
                break;
            case GraphBuilder::OutputType::CPU:
            case GraphBuilder::OutputType::Depth:
                break;
            }
        }

        char pipeName[256];
        sprintf(pipeName, "%s-pipe", m_name.c_str());
        m_pipeline = device->CreatePipelineState(ResourceName(pipeName), pipelineStateSetup);
        assert(m_pipeline);
    }

    if (m_flags & Flag_OneShot)
        m_renderCount = (int)device->GetSwapChainLength();
}

void GraphPass::Detach(Device* device)
{
    delete m_vertexBuffer;
    if (m_pipeline)
        device->DestroyPipelineState(m_pipeline);

    for(HashToDynamicDataPair pair : m_dynamicDataMap)
    {
        if (pair.second.m_material)
            MaterialManager::Free(pair.second.m_material);

        delete pair.second.m_pass;
    }
    m_dynamicDataMap.clear();
}

// add anything which would need us to recreate a RenderPass
// tbh as we don't have any separation of RenderPass and FrameBufffer, only attachment pointers really matter
uint32_t GraphPass::CalculateStateHash() const
{
    RollingCRC crc;
    for(int ai = 0; ai < m_numAttachmentRefsIncludingTemps; ++ai)
    {
        const AttachmentRef& ref = m_attachmentRefs[ai];

        crc.Add(ref.m_attachment->m_name); // previously we used m_attachment pointer directly, but this obviously varies per run. the name should be sufficient
        crc.Add(ref.m_viewData.m_key);
        crc.Add(ref.m_flags);
        crc.Add(ref.m_loadOp);
        crc.Add(ref.m_nextLayout);
    }
    return crc.Get();
}

// one SubPass can be used in a variety of ways depending on the supplied state hash.
// we cache these, in practice we'll only cache-miss on startup or when enabled flags change
void GraphPass::SetStateHash(Device* device, const uint32_t stateHash)
{
    if (m_name == "mainScene-applyLight")
        printf("plop\n");

    // TODO: there must be a better way to do this, std::find() for a key never seems to compile
    bool found = false;
    for (const HashToDynamicDataPair& pair : m_dynamicDataMap)
        if (pair.first == stateHash)
            found = true;

    if (!found)
    {
        DynamicData data;

        // create RenderPassSetup

        PassSetup renderPassSetup(m_name.c_str());

        for (const AttachmentRef* attachmentRef : m_outputs)
        {
            const Attachment* attachment = attachmentRef->m_attachment;

            // this seems reasonable, but means we create a RenderPass with no outputs, which crashes on 'firstTexture' logic
            //if (attachment->m_type == Pass::OutputType::CPU)
            //    continue;

            PassSetup::Output output;

            output.m_name = attachment->m_name;

            switch (attachmentRef->m_loadOp)
            {
            case GraphBuilder::LoadOp::LoadOp_DontCare:  output.m_loadOp = PassSetup::LoadOp_DontCare;  break;
            case GraphBuilder::LoadOp::LoadOp_Clear:     output.m_loadOp = PassSetup::LoadOp_Clear;     break;
            case GraphBuilder::LoadOp::LoadOp_Load:      output.m_loadOp = PassSetup::LoadOp_Load;      break;
            }
            // TODO: m_storeOp based on 'is it ever used again'

            output.m_needLayout = attachmentRef->m_needLayout;
            output.m_nextLayout = attachmentRef->m_nextLayout;
            output.m_texture = attachment->m_outputTexture;
            output.m_viewData = attachmentRef->m_viewData;
            output.m_isPresent = (attachment->m_type == GraphBuilder::OutputType::Present);      // TODO: probably these can become 'type'
            output.m_isFirstUse = (attachmentRef->m_flags & AttachmentRef::Flag_IsFirstReference);

            if (output.IsDepthStencil())
            {
                #if 1
                // this seems simpler, it also handles first use is 'debug' and the below case
                // if we knew we 'wrote all pixels', then DontCare would be preferable
                output.m_loadOp = output.m_isFirstUse ? PassSetup::LoadOp_Clear : PassSetup::LoadOp_Load;
                #else
                if (m_flags & Flag_StencilClear)
                    output.m_loadOp = RenderPassSetup::LoadOp_Clear; // logic is a bit weird, but should do the job
                // without this, our main opaque pass has a (redundant) depth/stencil clear (ie. we cleared in the skybox).
                // although setting 'Load' isn't very general purpose, it does solve the problem.
                // this has only been an issue since having the skybox render to the post-lighting target
                else
                    output.m_loadOp = RenderPassSetup::LoadOp_Load;
                #endif
            }
            else
            {
                output.m_clearColour = attachmentRef->m_clearColour;
            }

            renderPassSetup.m_outputs.push_back(output);
        }

        for (const AttachmentRef* attachmentRef : m_passInputs)
        {
            const Attachment* attachment = attachmentRef->m_attachment;
            PassSetup::Input input;

            input.m_name = attachment->m_name;
            input.m_needLayout = attachmentRef->m_needLayout;
            input.m_nextLayout = attachmentRef->m_nextLayout;
            input.m_texture = attachment->m_outputTexture;
            input.m_viewData = attachmentRef->m_viewData;
            input.m_canBindAsInput = ((attachmentRef->m_flags & AttachmentRef::Flag_CanBindAsInput) != 0);
            input.m_readStencil = ((attachmentRef->m_flags & AttachmentRef::Flag_ReadStencil) != 0);
            input.m_isFirstUse = (attachmentRef->m_flags & AttachmentRef::Flag_IsFirstReference);

            renderPassSetup.m_inputs.push_back(input);
        }

        #ifdef USE_FAKE_RENDER_PASSES
        if ((m_flags & Flag_UseRenderPass) == 0)
        {
            for (PassSetup::Output& output : renderPassSetup.m_outputs)
                output.m_isFirstUse = false;

            renderPassSetup.m_fakePass = true;
        }
        #endif

        data.m_pass = device->CreatePass(ResourceName(m_name.c_str()), renderPassSetup);

        // create Material
        size_t numValidPassInputs = 0;
        if (m_flags & Flag_IsCallbackPass)
        {
            // we don't need a material if we're a callback pass (worst: we might not have a pipeline)
        }
        else
        {
            // DebugQuad was the only thing to use temp inputs, and it created it's own Material
            // for now we'll extend the check so temp inputs with sampler names are valid (same test appears below)
            // This does mean we'll create statehash variants per input (which is particularly bad for the debug texture viewer), but it's more usable
            for (AttachmentRef* input : m_passInputs)
                if ((input->m_flags & AttachmentRef::Flag_IsTempInput) == 0 || input->m_samplerName)
                    numValidPassInputs++;
        }

        if (numValidPassInputs || m_fileInputs[ShaderType_Vert].size() || m_fileInputs[ShaderType_Frag].size() || m_shaderData[ShaderType_Vert].m_uniformData.size() || m_shaderData[ShaderType_Frag].m_uniformData.size())
        {
            MaterialSetup matSetup;

            char materialName[256];
            sprintf(materialName, "pass-%s-%x", m_name.c_str(), stateHash); // add in the state hash so it's unique
            matSetup.m_name = materialName;

            if (!strcmp(materialName, "pass-shading"))
                printf("test\n");

            size_t textureIndex[num_ShaderType] = { 0 };
            for (AttachmentRef* input : m_passInputs)
            {
                if ((input->m_flags & AttachmentRef::Flag_IsTempInput) == 0 || input->m_samplerName)
                {
                    MaterialTextureSetup texSetup(input->m_samplerName);
                    assertm(input->m_samplerName, "sampler name not provided, required for reflection");
                    texSetup.m_existingTexture = input->m_attachment->m_outputTexture;
                    texSetup.m_viewData = input->m_viewData;
                    texSetup.m_sampler = input->m_samplerSetup;

                    if (input->m_needLayout == TextureLayout_ReadWrite)
                        texSetup.m_dsReadOnly = true;

                    if (input->m_flags & AttachmentRef::Flag_ReadStencil)
                        texSetup.m_stencilRead = true;

                    if (input->m_flags & AttachmentRef::Flag_SkipDescriptorWrite)
                        texSetup.m_skipDescriptorWrite = true;

                    matSetup.SetTexture(ShaderType_Frag, texSetup);
                }
            }

            for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            {
                for (FileInput& input : m_fileInputs[shaderType])
                {
                    MaterialTextureSetup texSetup(input.m_samplerName);
                    if (input.m_filenames.size() == 1)
                        texSetup.Init(input.m_filenames[0]);
                    else
                        texSetup.InitArray(input.m_samplerName, input.m_filenames); // TODO: first param fairly arbitrary
                    texSetup.m_forceLinear = input.m_forceLinear;
                    texSetup.m_sampler = input.m_samplerSetup;
                    matSetup.SetTexture((ShaderType)shaderType, texSetup);
                }

                for (const GraphNode::UniformData* data : m_shaderData[shaderType].m_uniformData)
                {
                    matSetup.AddConstantBuffer(data->m_bufferName, (ShaderType)shaderType, data->m_data, data->m_numBytes);
                }

                for (const GraphNode::StorageData* data : m_shaderData[shaderType].m_storageData)
                {
                    MaterialSetup::StorageBufferSetup sbSetup;
                    sbSetup.m_bufferName = data->m_bufferName;
                    sbSetup.m_shaderType = (ShaderType)shaderType;
                    sbSetup.m_structSize = data->m_structSize;
                    sbSetup.m_numStructs = data->m_numStructs;
                    matSetup.AddStorageBuffer(sbSetup);
                }
            }

            for (MaterialSetup::CustomSamplerSetup& samplerSetup : m_customSamplerSetups)
                matSetup.AddCustomSampler(samplerSetup);

            data.m_material = MaterialManager::Alloc(m_pipeline, matSetup);
        }
        else
            data.m_material = nullptr;

        m_dynamicDataMap[stateHash] = data;
    }

    m_stateHash = stateHash;
    m_currDynamicData = &m_dynamicDataMap[stateHash];
}

void GraphPass::UpdateBuffers(Device* device)
{
    Material* material = m_currDynamicData->m_material;

    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        for (GraphNode::UniformData* data : m_shaderData[shaderType].m_uniformData)
        {
            if (data->m_dirty)
            {
                const size_t handle = device->GetMaterialUnformBufferHandle(material, (ShaderType)shaderType, data->m_bufferName);
                void* bytes = device->MapMaterialUniformBuffer(material, (ShaderType)shaderType, handle);
                memcpy(bytes, data->m_data, data->m_numBytes);
                device->UnmapMaterialUniformBuffer(material, (ShaderType)shaderType, handle);
            }
        }

        for (GraphNode::StorageData* data : m_shaderData[shaderType].m_storageData)
        {
            if (data->m_dirty)
            {
                const size_t handle = device->GetMaterialStorageBufferHandle(material, (ShaderType)shaderType, data->m_bufferName);
                void* buffer = device->MapMaterialStorageBuffer(material, (ShaderType)shaderType, handle);
                memcpy(buffer, data->m_data, data->m_structSize * data->m_numStructs);
                device->UnmapMaterialStorageBuffer(material, (ShaderType)shaderType, handle);
            }
        }
    }

    if (m_dynamicVertexData && m_dynamicVertexData->m_dirty)
    {
        void* data = device->Map(m_vertexBuffer);
        memcpy(data, m_dynamicVertexData->m_data, sizeof(GraphNode::Vertex) * NumVertex);
        device->Unmap(m_vertexBuffer);
    }
}

void GraphPass::ClearDirtyFlags()
{
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        for(GraphNode::UniformData* data : m_shaderData[shaderType].m_uniformData)
            data->m_dirty = false;

    if (m_dynamicVertexData)
        m_dynamicVertexData->m_dirty = false;
}

void GraphPass::Begin(Device* device)
{
    if (m_name == "assao-blur-pass-1-blur-1"/*"assao-apply"*/)
        m_name = m_name;

#ifdef USE_FAKE_RENDER_PASSES
#else
    if (m_flags & Flag_UseRenderPass)
#endif
    {
        // >> fudge for texture viewer in DebugGraphNode - though it doesn't currently use them #attachmenthell
        // at time of writing tempInputs isn't used, but it seems potentially useful so will keep it for now
        std::vector<Texture*> allInputs, tempInputs;
        for (const AttachmentRef* ref : m_passInputs)
            if ((ref->m_flags & AttachmentRef::Flag_IsTempInput) == 0)
                allInputs.push_back(ref->m_attachment->m_outputTexture);
            else
                tempInputs.push_back(ref->m_attachment->m_outputTexture);
        for (const AttachmentRef* ref : m_outputs)
            if (ref->m_loadOp == GraphBuilder::LoadOp_Load)
                allInputs.push_back(ref->m_attachment->m_outputTexture);
        m_ownerNode->PreRenderSubPass(device, allInputs, tempInputs, m_callbackID);
        // <<

        assert(m_currDynamicData->m_pass);
        device->BeginPass(m_currDynamicData->m_pass);
    }
}

void GraphPass::Render(Device* device)
{
    if (m_name == "mainScene-applyLight" /*"assao-depth-mips-1"*//*"assao-apply"*/)
        m_name = m_name;

    UpdateBuffers(device); // hack to try and force an update of UB before next frame

    if (m_pipelineStateVariant)
        device->PushPipelineStateVariant(*m_pipelineStateVariant); // TODO: for deferred this means the whole scene render will be set deferred *including transparent*

    if (m_flags & Flag_IsCallbackPass)
    {
        if (m_pipeline)
        {
            device->SetPipelineState(m_pipeline);
            // is it ok NOT to set a vertex buffer at this point?
            if (m_currDynamicData->m_material)
                device->SetMaterial(m_currDynamicData->m_material);
        }

        GraphNode::RenderData renderData;
        renderData.m_callbackID = m_callbackID;
        renderData.m_input = m_currDynamicData->m_material;

        for (const AttachmentRef* ref : m_outputs)
        {
            GraphNode::RenderData::Output output;

            switch (ref->m_attachment->m_type)
            {
            case GraphBuilder::OutputType::CPU:
                output.m_texture = ref->m_attachment->m_stagingTexture;
                break;

            default:
                output.m_texture = ref->m_attachment->m_outputTexture;
                break;
            }

            output.m_viewData = ref->m_viewData;
            renderData.m_outputs.push_back(output);
        }

        m_ownerNode->RenderSubPass(device, renderData);

        for (const AttachmentRef* ref : m_outputs)
        {
            if (ref->m_attachment->m_type == GraphBuilder::OutputType::CPU)
            {
                device->CopyTexture(
                    ref->m_attachment->m_stagingTexture,
                    ref->m_attachment->m_outputTexture,
                    false);
            }
        }
    }
    else
    {
        device->SetPipelineState(m_pipeline);
        device->SetVertexBuffer(m_vertexBuffer);
        if (m_currDynamicData->m_material)
            device->SetMaterial(m_currDynamicData->m_material);
        else
            assert(false); // setting a pipeline without a material (descriptor set) is /probably/ an error, might want some whitelisting here
        device->Draw(4, 0);
    }

    if (m_pipelineStateVariant)
        device->PopPipelineStateVariant();
}

void GraphPass::End(Device* device)
{
#ifdef USE_FAKE_RENDER_PASSES
#else
    if (m_flags & Flag_UseRenderPass)
#endif
        device->EndPass(m_currDynamicData->m_pass);

    //TODO:m_currDynamicData = nullptr;
}