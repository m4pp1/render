#include "stdafx.h"
#include "Renderer/Pass/Chain/SubPass.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Device.h"

const int NumVertex = 4;
Pass::Vertex s_quadVertexBuffer[NumVertex] =
{
    { { -1, -1, 0 },{ 0, 1 } },
    { { -1,  1, 0 },{ 0, 0 } },
    { {  1, -1, 0 },{ 1, 1 } },
    { {  1,  1, 0 },{ 1, 0 } },
};

SubPass::SubPass(const Pass::SubPassSetup& passSetup)
    : m_name(passSetup.m_name)
    //, m_depthStencil(nullptr)
    , m_numAttachmentRefs(0)
    , m_flags(0)
    , m_stencilTest(passSetup.m_stencilTest)
    , m_constVertexData(passSetup.m_constVertexData)
    , m_dynamicVertexData(passSetup.m_dynamicVertexData)
    , m_ownerPass(nullptr)
    , m_pipelineStateVariant(passSetup.m_pipelineStateVariant)
    , m_vertexBuffer(nullptr)
    , m_pipeline(nullptr)
    , m_material(nullptr)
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

    if (passSetup.m_useCustomClearColour)
        m_clearColour = passSetup.m_customClearColour;
    else
        m_clearColour = { Device::s_clearColour[0], Device::s_clearColour[1], Device::s_clearColour[2], Device::s_clearColour[3] };

    assertm((m_constVertexData != nullptr) + (m_dynamicVertexData != nullptr) <= 1, "at most one of m_constVertexData and m_dynamicVertexData should be non-null");
}

void SubPass::Attach(Device* device)
{
    if (m_name == "ApplyGlow")
        printf("plop\n");

    if (!(m_flags & Flag_IsCallbackPass) || m_shaderData[ShaderType_Vert].HasShader())
    {
        // shaders

        ShaderCodeSetup vertSetup(ShaderType_Vert, m_shaderData[ShaderType_Vert].m_name);
        ShaderCodeSetup fragSetup(ShaderType_Frag, m_shaderData[ShaderType_Frag].m_name);

        if (m_shaderData[ShaderType_Vert].m_defines.length()) vertSetup.AddCommaDelimitedDefinesString(m_shaderData[ShaderType_Vert].m_defines.c_str());
        if (m_shaderData[ShaderType_Frag].m_defines.length()) fragSetup.AddCommaDelimitedDefinesString(m_shaderData[ShaderType_Frag].m_defines.c_str());

        std::shared_ptr<ShaderCode> vertShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertSetup));
        std::shared_ptr<ShaderCode> fragShaderCode = std::unique_ptr<ShaderCode>(device->Compile(fragSetup));

        // vertex layout

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3); // we actually only use Float2, but this is suitable for water
        if (m_shaderData[ShaderType_Vert].m_name == "DeferredLightingVertex.hlsl") // DEFERRED_HACK
            layoutSetup.Add(VertexLayoutSetup::Semantic_Padding, 0, VertexLayoutSetup::Format_Float2);
        else
            layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        std::shared_ptr<VertexLayout> vertexLayout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertShaderCode.get()));

        // vertex buffer

        struct Vertex
        {
            DirectX::XMFLOAT3 pos; // as above
            DirectX::XMFLOAT2 uv;
        };

        char vbName[256];
        sprintf_s(vbName, "%s-vb", m_name.c_str());
        Pass::Vertex* vertexData = s_quadVertexBuffer;
        bool isDynamic = (m_dynamicVertexData && m_dynamicVertexData->m_data);
        if (m_constVertexData)
            vertexData = m_constVertexData;
        if (m_dynamicVertexData)
            vertexData = m_dynamicVertexData->m_data;
        m_vertexBuffer = device->CreateVertexBuffer(ResourceName(vbName), vertexData, (UINT)sizeof(Vertex), (UINT)NumVertex, vertexLayout.get(), isDynamic);

        // pipeline

        PipelineStateSetup pipelineStateSetup(
            vertShaderCode,
            fragShaderCode,
            vertexLayout,
            DeviceTopology_TriStrip);

        if ((m_flags & Flag_DepthWrite)==0)
            pipelineStateSetup.m_depthStencil.m_depthWrite = false;

        if ((m_flags & Flag_DepthTest) == 0)
            pipelineStateSetup.m_depthStencil.m_depthTest = false;

        if (m_flags & Flag_StencilClear)
            pipelineStateSetup.m_depthStencil.m_stencilClear = true;

        switch (m_stencilTest)
        {
            case Pass::StencilTest_None:
                break;
            case Pass::StencilTest_IfSet:
                pipelineStateSetup.m_depthStencil.m_stencilTest = true;
                break;
            case Pass::StencilTest_IfClear:
                pipelineStateSetup.m_depthStencil.m_stencilTest = true;
                pipelineStateSetup.m_depthStencil.m_stencilTestFlipped = true;
                break;
        }

        for (const AttachmentRef* attachmentRef : m_outputs)
        {
            switch (attachmentRef->m_attachment->m_type)
            {
            case Pass::OutputType::Default:
            case Pass::OutputType::Present:
                {
                    BlendStateSetup blendState;

                    blendState.m_blendMode = attachmentRef->m_blendMode;

                    pipelineStateSetup.m_perPassBlend.push_back(blendState);
                }
                break;
            }
        }

        char pipeName[256];
        sprintf_s(pipeName, "%s-pipe", m_name.c_str());
        m_pipeline = device->CreatePipelineState(ResourceName(pipeName), pipelineStateSetup);
    }

    // create Material

    if (m_passInputs.size() || m_fileInputs[ShaderType_Vert].size() || m_fileInputs[ShaderType_Frag].size() || m_shaderData[ShaderType_Vert].m_uniformData.size() || m_shaderData[ShaderType_Frag].m_uniformData.size())
    {
        MaterialSetup matSetup;

        char materialName[256];
        sprintf_s(materialName, "pass-%s", m_name.c_str()); // TODO: is this genuinely unique?
        matSetup.m_name = materialName;

        if (!strcmp(materialName, "pass-shading"))
            printf("test\n");

        size_t textureIndex[num_ShaderType] = { 0 };
        for (AttachmentRef* input : m_passInputs)
        {
            MaterialTextureSetup texSetup(input->m_samplerName);//MaterialTextureSetup texSetup((int)textureIndex[ShaderType_Frag]++, MaterialTextureSetup::SekritCode);
            assertm(input->m_samplerName, "sampler name not provided, required for reflection");
            texSetup.m_existingTexture = input->m_attachment->m_outputTexture;
            texSetup.m_sampler = input->m_samplerSetup;

            if (input->m_needLayout == TextureLayout_ReadWrite)
                texSetup.m_dsReadOnly = true;

            if (input->m_flags & AttachmentRef::Flag_ReadStencil)
                texSetup.m_stencilRead = true;

            matSetup.SetTexture(ShaderType_Frag, texSetup);
        }

        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
            for (FileInput& input : m_fileInputs[shaderType])
            {
                MaterialTextureSetup texSetup(input.m_samplerName);//MaterialTextureSetup texSetup((int)textureIndex[shaderType]++, MaterialTextureSetup::SekritCode);
                if (input.m_filenames.size() == 1)
                    texSetup.Init(input.m_filenames[0]);
                else
                    texSetup.InitArray("array", input.m_filenames);
                texSetup.m_forceLinear = input.m_forceLinear;
                texSetup.m_sampler = input.m_samplerSetup;
                matSetup.SetTexture((ShaderType)shaderType, texSetup);
            }

            for (const Pass::UniformData* data : m_shaderData[shaderType].m_uniformData)
            {
                matSetup.AddConstantBuffer(data->m_bufferName, (ShaderType)shaderType, data->m_data, data->m_numBytes);
            }

            for (const Pass::StorageData* data : m_shaderData[shaderType].m_storageData)
            {
                MaterialSetup::StorageBufferSetup sbSetup;
                sbSetup.m_bufferName = data->m_bufferName;
                sbSetup.m_shaderType = (ShaderType)shaderType;
                sbSetup.m_structSize = data->m_structSize;
                sbSetup.m_numStructs = data->m_numStructs;
                matSetup.AddStorageBuffer(sbSetup);
            }
        }

        m_material = MaterialManager::Alloc(m_pipeline, matSetup);
    }

    // create RenderPassSetup

    RenderPassSetup renderPassSetup(m_name.c_str());

    RenderPassSetup::LoadOp loadOp;
    switch (m_outputLoadOp)
    {
    case Pass::LoadOp::LoadOp_DontCare:  loadOp = RenderPassSetup::LoadOp_DontCare;  break;
    case Pass::LoadOp::LoadOp_Clear:     loadOp = RenderPassSetup::LoadOp_Clear;     break;
    case Pass::LoadOp::LoadOp_Load:      loadOp = RenderPassSetup::LoadOp_Load;      break;
    }

    for (const AttachmentRef* attachmentRef : m_outputs)
    {
        const Attachment* attachment = attachmentRef->m_attachment;
        RenderPassSetup::Output output;

        output.m_name = attachment->m_name;
        output.m_loadOp = loadOp;
        // TODO: m_storeOp based on 'is it ever used again'

        output.m_needLayout = attachmentRef->m_needLayout;
        output.m_nextLayout = attachmentRef->m_nextLayout;
        output.m_renderTarget = attachment->m_outputTexture;
        output.m_isPresent = (attachment->m_type == Pass::OutputType::Present);      // TODO: probably these can become 'type'
        output.m_isDepthStencil = (attachment->m_type == Pass::OutputType::Depth);   //
        output.m_isFirstUse = (attachmentRef->m_flags & AttachmentRef::Flag_IsFirstReference);

        if (output.m_isDepthStencil)
        {
            if (m_flags & Flag_StencilClear)
                output.m_loadOp = RenderPassSetup::LoadOp_Clear; // logic is a bit weird, but should do the job
            // without this, our main opaque pass has a (redundant) depth/stencil clear (ie. we cleared in the skybox).
            // although setting 'Load' isn't very general purpose, it does solve the problem.
            // this has only been an issue since having the skybox render to the post-lighting target
            else
                output.m_loadOp = RenderPassSetup::LoadOp_Load;
        }
        else
        {
            output.m_clearColour = m_clearColour;
        }

        renderPassSetup.m_outputs.push_back(output);
    }

    for (const AttachmentRef* attachmentRef : m_passInputs)
    {
        const Attachment* attachment = attachmentRef->m_attachment;
        RenderPassSetup::Input input;

        input.m_name = attachment->m_name;
        input.m_needLayout = attachmentRef->m_needLayout;
        input.m_nextLayout = attachmentRef->m_nextLayout;
        input.m_texture = attachment->m_outputTexture;
        input.m_canBindAsInput = ((attachmentRef->m_flags & AttachmentRef::Flag_CanBindAsInput) != 0);
        input.m_isDepthStencil = (attachment->m_type == Pass::OutputType::Depth);
        input.m_readStencil = ((attachmentRef->m_flags & AttachmentRef::Flag_ReadStencil) != 0);

        renderPassSetup.m_inputs.push_back(input);
    }

    m_renderPass = device->CreateRenderPass(ResourceName(m_name.c_str()), renderPassSetup);

    if (m_flags & Flag_OneShot)
        m_renderCount = (int)device->GetSwapChainLength();
}

void SubPass::Detach()
{
    if (m_material)
    {
        MaterialManager::Free(m_material);
        m_material = nullptr;
    }

    delete m_vertexBuffer;
    delete m_pipeline;
    delete m_renderPass;
}

void SubPass::UpdateBuffers(Device* device)
{
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        for (Pass::UniformData* data : m_shaderData[shaderType].m_uniformData)
        {
            if (data->m_dirty)
            {
                const size_t handle = device->GetMaterialUnformBufferHandle(m_material, (ShaderType)shaderType, data->m_bufferName);
                void* bytes = device->MapMaterialUniformBuffer(m_material, (ShaderType)shaderType, handle);
                memcpy(bytes, data->m_data, data->m_numBytes);
                device->UnmapMaterialUniformBuffer(m_material, (ShaderType)shaderType, handle);
            }
        }

        for (Pass::StorageData* data : m_shaderData[shaderType].m_storageData)
        {
            if (data->m_dirty)
            {
                const size_t handle = device->GetMaterialStorageBufferHandle(m_material, (ShaderType)shaderType, data->m_bufferName);
                void* buffer = device->MapMaterialStorageBuffer(m_material, (ShaderType)shaderType, handle);
                memcpy(buffer, data->m_data, data->m_structSize * data->m_numStructs);
                device->UnmapMaterialStorageBuffer(m_material, (ShaderType)shaderType, handle);
            }
        }
    }

    if (m_dynamicVertexData && m_dynamicVertexData->m_dirty)
    {
        void* data = device->Map(m_vertexBuffer);
        memcpy(data, m_dynamicVertexData->m_data, sizeof(Pass::Vertex) * NumVertex);
        device->Unmap(m_vertexBuffer);
    }
}

void SubPass::ClearDirtyFlags()
{
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        for(Pass::UniformData* data : m_shaderData[shaderType].m_uniformData)
            data->m_dirty = false;

    if (m_dynamicVertexData)
        m_dynamicVertexData->m_dirty = false;
}

void SubPass::Begin(Device* device)
{
    if (m_flags & Flag_UseRenderPass)
    {
        assert(m_renderPass);
        device->BeginPass(m_renderPass);
    }
}

void SubPass::Render(Device* device)
{
    if (m_name == "godrays-build-occlusion")
        m_name == m_name;

    if (m_flags & Flag_OneShot)
    {
        if (m_renderCount > 0)
            m_renderCount--;
        else
            return;
    }

    UpdateBuffers(device); // hack to try and force an update of UB before next frame

    if (m_pipelineStateVariant)
        device->PushPipelineStateVariant(*m_pipelineStateVariant); // TODO: for deferred this means the whole scene render will be set deferred *including transparent*

    if (m_flags & Flag_IsCallbackPass)
    {
        if (m_pipeline)
        {
            device->SetPipelineState(m_pipeline);
            // is it ok NOT to set a vertex buffer at this point?
            device->SetMaterial(m_material);
        }

        Pass::RenderData renderData;
        renderData.m_callbackID = m_callbackID;
        renderData.m_input = m_material;

        for (const AttachmentRef* ref : m_outputs)
        {
            switch (ref->m_attachment->m_type)
            {
            case Pass::OutputType::CPU:
                renderData.m_outputs.push_back(ref->m_attachment->m_stagingTexture);
                break;

            default:
                renderData.m_outputs.push_back(ref->m_attachment->m_outputTexture);
                break;
            }
        }

        m_ownerPass->Render(device, renderData);

        for (const AttachmentRef* ref : m_outputs)
        {
            if (ref->m_attachment->m_type == Pass::OutputType::CPU)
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
        device->SetMaterial(m_material);
        device->Draw(4, 0);
    }

    if (m_pipelineStateVariant)
        device->PopPipelineStateVariant();
}

void SubPass::End(Device* device)
{
    if (m_flags & Flag_UseRenderPass)
        device->EndPass(m_renderPass);

#if 0 // let's try to handle this inside the RenderPass instead
    // manually trasition Attachments which we couldn't layout transition during the RenderPass
    // because we couldn't use them as input attachments due to size differences
    for (AttachmentRef* attachmentRef : m_passInputs)
    {
        Attachment* attachment = attachmentRef->m_attachment;

        if (attachmentRef->m_nextLayout != attachmentRef->m_needLayout &&
            (attachmentRef->m_flags & AttachmentRef::Flag_CanBindAsInput) == 0)
        {
            device->TransitionTextureLayout(attachment->m_outputTexture, attachmentRef->m_needLayout, attachmentRef->m_nextLayout);
        }
    }
#endif
}