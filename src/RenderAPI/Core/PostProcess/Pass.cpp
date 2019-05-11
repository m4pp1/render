#include "stdafx.h"
#include "RenderAPI/Core/PostProcess/Pass.h"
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
PostProcess::Vertex s_quadVertexBuffer[NumVertex] =
{
    { { -1, -1, 0 },{ 0, 1 } },
    { { -1,  1, 0 },{ 0, 0 } },
    { {  1, -1, 0 },{ 1, 1 } },
    { {  1,  1, 0 },{ 1, 0 } },
};

Pass::Pass(const PostProcess::PassSetup& passSetup)
    : m_name(passSetup.m_name)
    //, m_depthStencil(nullptr)
    , m_flags(0)
    , m_vertShaderName(passSetup.m_vertShaderName)
    , m_fragShaderName(passSetup.m_fragShaderName)
    , m_vertexData(passSetup.m_vertexData ? passSetup.m_vertexData : s_quadVertexBuffer)
    , m_vertUniformData(passSetup.m_vertUniformData)
    , m_fragUniformData(passSetup.m_fragUniformData)
    , m_vertShaderDefines(passSetup.m_vertShaderDefines)
    , m_fragShaderDefines(passSetup.m_fragShaderDefines)
    , m_postProcess(nullptr)
    , m_pipelineStateVariant(passSetup.m_pipelineStateVariant)
    , m_vertexBuffer(nullptr)
    , m_pipeline(nullptr)
    , m_material(nullptr)
{
    if (passSetup.m_oneShot)
        m_flags |= Flag_OneShot;
}

void Pass::Attach(Device* device)
{
    //if (m_name == "tonemap-apply")
    //    printf("plop\n");

    if (m_flags & Flag_IsMainPass)
    {
        m_vertUniformData = nullptr;
        m_fragUniformData = nullptr;
    }
    else if ( !(m_flags & Flag_IsCallbackPass) || m_vertShaderName )
    {
        // shaders

        ShaderCodeSetup vertSetup(ShaderType_Vert, m_vertShaderName); // FullScreenEffect actually uses GenericUVVertex.hlsl (also takes float3, not 2 as you'd expect), but this will do
        ShaderCodeSetup fragSetup(ShaderType_Frag, m_fragShaderName);

        if (m_vertShaderDefines.length()) vertSetup.AddCommaDelimitedDefinesString(m_vertShaderDefines.c_str());
        if (m_fragShaderDefines.length()) fragSetup.AddCommaDelimitedDefinesString(m_fragShaderDefines.c_str());

        std::shared_ptr<ShaderCode> vertShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertSetup));
        std::shared_ptr<ShaderCode> fragShaderCode = std::unique_ptr<ShaderCode>(device->Compile(fragSetup));

        // vertex layout

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3); // we actually only use Float2, but this is suitable for water
        if (m_vertShaderName == "DeferredLightingVertex.hlsl") // DEFERRED_HACK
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
        m_vertexBuffer = device->CreateVertexBuffer(ResourceName(vbName), m_vertexData, (UINT)sizeof(Vertex), (UINT)NumVertex, vertexLayout.get(), false);

        // pipeline

        PipelineStateSetup pipelineStateSetup(
            vertShaderCode,
            fragShaderCode,
            vertexLayout,
            DeviceTopology_TriStrip);

        if (m_name == "mainScene-applyLightGlobal")
            pipelineStateSetup.m_depthStencil.m_depthWrite = false;

        for (const AttachmentRef& attachmentRef : m_outputs)
        {
            if (attachmentRef.m_attachment->m_isDepthStencil == false)
            {
                BlendStateSetup blendState;

                switch (attachmentRef.m_blendMode)
                {
                case BlendMode_None:    break;
                case BlendMode_Add:     blendState.AdditiveBlend = true; break;
                case BlendMode_Alpha:   blendState.AlphaBlend = true; break;
                default:                assert(false); break;
                }

                pipelineStateSetup.m_perPassBlend.push_back(blendState);
            }
        }

        char pipeName[256];
        sprintf_s(pipeName, "%s-pipe", m_name.c_str());
        m_pipeline = device->CreatePipelineState(ResourceName(pipeName), pipelineStateSetup);

        // copy uniform pointer

        m_vertUniformData = m_vertUniformData;
        m_fragUniformData = m_fragUniformData;

        // create Material

        {
            MaterialSetup matSetup;

            char materialName[256];
            sprintf_s(materialName, "pass-%s", m_name.c_str()); // TODO: is this genuinely unique?
            matSetup.m_name = materialName;

            size_t textureIndex = 0;
            for (AttachmentRef& input : m_inputs)
            {
                MaterialTextureSetup texSetup((int)textureIndex++);
                texSetup.m_existingTexture = input.m_attachment->m_texture;
                texSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
                texSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

                matSetup.SetTexture(ShaderType_Frag, texSetup);
            }

            if (m_name == "refract-water" || m_name == "reflect-water")
            {
                MaterialTextureSetup roughnessTexSetup(0);
                roughnessTexSetup.Init("terrain/seamask-blur.tga");
                roughnessTexSetup.m_forceLinear = true;
                matSetup.SetTexture(ShaderType_Vert, roughnessTexSetup);

                MaterialTextureSetup heightmapTexSetup(1);
                heightmapTexSetup.Init("terrain/water 0340normal.png");
                heightmapTexSetup.m_forceLinear = true;
                matSetup.SetTexture(ShaderType_Vert, heightmapTexSetup);
            }

            if (m_name == "refract-water")
            {
                MaterialTextureSetup waterTexSetup(2);
                waterTexSetup.Init("terrain/seamless-water-texture-animation-design-ideas-1.png");
                matSetup.SetTexture(ShaderType_Frag, waterTexSetup);
            }

            if (m_vertUniformData)
                matSetup.AddConstantBuffer(MaterialUniformSlot_Effect, ShaderType_Vert, m_vertUniformData->m_data, m_vertUniformData->m_numBytes);

            if (m_fragUniformData)
                matSetup.AddConstantBuffer(MaterialUniformSlot_Effect, ShaderType_Frag, m_fragUniformData->m_data, m_fragUniformData->m_numBytes);

            m_material = MaterialManager::Alloc(matSetup);
        }
    }

    // create RenderPassSetup

    RenderPassSetup renderPassSetup(m_name.c_str());
    //renderPassSetup.m_depthStencil = m_depthStencil;

    //if (m_flags & Flag_IsMainPass) // TODO: bit hacky, but will do for now
    //    renderPassSetup.m_clearDepthStencil = true;

    for (const AttachmentRef& attachmentRef : m_outputs)
    {
        const Attachment* attachment = attachmentRef.m_attachment;
        RenderPassSetup::Output output;

        output.m_name = attachment->m_name;
        //output.m_blendMode = m_blendMode;

        if (attachment->m_isDepthStencil)
        {
            if (m_flags & Flag_IsMainPass)
            {
                if (m_flags & Flag_WritesAllPixels)
                    output.m_loadOp = RenderPassSetup::LoadOp_DontCare;
                else
                    output.m_loadOp = RenderPassSetup::LoadOp_Clear;
            }
            else
                output.m_loadOp = RenderPassSetup::LoadOp_Load;
        }
        else
        {
            switch (attachmentRef.m_blendMode)
            {
            case BlendMode_None:
                if (m_flags & Flag_WritesAllPixels)
                    output.m_loadOp = RenderPassSetup::LoadOp_DontCare;
                else
                    output.m_loadOp = RenderPassSetup::LoadOp_Clear;
                break;
            default:
                output.m_loadOp = RenderPassSetup::LoadOp_Load;
                break;
            }
        }

        // TODO: m_storeOp based on 'is it ever used again'

        output.m_transitionToWrite = ((attachmentRef.m_flags & AttachmentRef::Flag_TransitionToWrite) != 0);
        output.m_renderTarget = attachment->m_texture;
        output.m_isPresent = attachment->m_isPresent;//((m_flags & Pass::Flag_IsPresent) != 0);
        output.m_isDepthStencil = attachment->m_isDepthStencil;

        renderPassSetup.m_outputs.push_back(output);
    }

    for (const AttachmentRef& attachmentRef : m_inputs)
    {
        const Attachment* attachment = attachmentRef.m_attachment;
        RenderPassSetup::Input input;

        input.m_name = attachment->m_name;
        input.m_transitionToWrite = ((attachmentRef.m_flags & AttachmentRef::Flag_TransitionToWrite) != 0);
        input.m_texture = attachment->m_texture;
        input.m_canBindAsInput = ((attachmentRef.m_flags & AttachmentRef::Flag_CanBindAsInput) != 0);
        input.m_isDepthStencil = attachment->m_isDepthStencil;

        renderPassSetup.m_inputs.push_back(input);
    }

    m_renderPass = device->CreateRenderPass(ResourceName(m_name.c_str()), renderPassSetup);

    if (m_flags & Flag_OneShot)
        m_renderCount = (int)device->GetSwapChainLength();
}

void Pass::Detach()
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

void Pass::UpdateUniformBuffers(Device* device)
{
    UpdateUniformBuffer(device, ShaderType_Vert, m_vertUniformData);
    UpdateUniformBuffer(device, ShaderType_Frag, m_fragUniformData);
}

void Pass::UpdateUniformBuffer(Device* device, ShaderType shaderType, PostProcess::UniformData* uniformData)
{
    if (uniformData && uniformData->m_dirty)
    {
        void* bytes = device->Map(m_material, shaderType, MaterialUniformSlot_Effect);
        memcpy(bytes, uniformData->m_data, uniformData->m_numBytes);
        device->Unmap(m_material, shaderType, MaterialUniformSlot_Effect);

        uniformData->m_dirty = false;
    }
}

void Pass::Begin(Device* device)
{
    assert(m_renderPass);
    device->BeginPass(m_renderPass);
}

void Pass::Render(Device* device)
{
    if (m_flags & Flag_OneShot)
    {
        if (m_renderCount > 0)
            m_renderCount--;
        else
            return;
    }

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

        m_postProcess->Render(device, m_material, m_postProcessPassID);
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

void Pass::End(Device* device)
{
    device->EndPass(m_renderPass);

    // manually trasition Attachments which we couldn't layout transition during the RenderPass
    // because we couldn't use them as input attachments due to size differences
    for (AttachmentRef& attachmentRef : m_inputs)
    {
        Attachment* attachment = attachmentRef.m_attachment;

        if ((attachmentRef.m_flags & AttachmentRef::Flag_TransitionToWrite) != 0 &&
            (attachmentRef.m_flags & AttachmentRef::Flag_CanBindAsInput)    == 0 &&
            attachment->m_isDepthStencil == false) // HACK_DEPTH_STENCIL_GENERAL
        {
            device->TransitionTextureForWrite(attachment->m_texture);
        }
    }
}