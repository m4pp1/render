#include "stdafx.h"
#include "Renderer/Feature/DeferredLighting.h"
#include "Renderer/Feature/FullScreenEffect.h"
#include "Renderer/Mesh/UnitSphere.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceOptions.h"

#define OPT_LIGHT_SCISSOR
#define OPT_LIGHT_STENCIL // beware: for very large lights, the low tessalation will start to cause nasty artifacting

DirectX::XMFLOAT3 DeferredLighting::s_quadVertexBuffer[4] =
{
    DirectX::XMFLOAT3(-1, -1, 0),
    DirectX::XMFLOAT3(-1,  1, 0),
    DirectX::XMFLOAT3( 1, -1, 0),
    DirectX::XMFLOAT3( 1,  1, 0),
};

// if this is too low, then the lighting will get cut off at the edge this 
// low poly sphere we'll use for stencilling, 20 looked good. 16 is probably a bit conservative but looks about okay
const unsigned int LightSubdiv = 12;
const unsigned int HugeLightSubDiv = 32;

// this means we draw the light stencil slightly too large, 
// but hopefully accounts for the inaccuracies of a lower poly sphere.
// the higher the value, the more redundant pixels we shade, but we lower our vertex shader hit
const float LightRadiusMultiplier = 1.1f;

DeferredLighting::DeferredLighting(Device* device, const LightingConfig& globalLightingConfig, const int width, const int height)
    :   m_device(device)
{
    m_numDeferredLights = 0;

    m_targetDiffuse = device->CreateRenderTarget(ResourceName("DeferredDiffuse"), width, height, 1, DeviceRenderTargetFormat_ARGB_Float);
    m_targetSpecular = device->CreateRenderTarget(ResourceName("DeferredSpecular"), width, height, 1, DeviceRenderTargetFormat_ARGB_U8);
    #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
    m_targetNormal = device->CreateRenderTarget(ResourceName("DeferredNormal"), width, height, 1, DeviceRenderTargetFormat_ARGB_Float);
    #else
    m_targetNormal = device->CreateRenderTarget(ResourceName("DeferredNormal"), width, height, 1, DeviceRenderTargetFormat_ARGB_U8_Linear);
    #endif
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    m_targetPosition1 = device->CreateRenderTarget(ResourceName("DeferredPos1"), width, height, 1, DeviceRenderTargetFormat_ARGB_Float);
    m_targetPosition2 = device->CreateRenderTarget(ResourceName("DeferredPos2"), width, height, 1, DeviceRenderTargetFormat_ARGB_Float);
    #endif

    m_deferredLightingPixelConstantBuffer = device->CreateConstantBuffer(ResourceName("deferredLightingPCB"), NULL, sizeof(DeferredLightingPixelConstantBuffer), true);
    m_deferredLightingVertexConstantBuffer = device->CreateConstantBuffer(ResourceName("deferredLightingVCB"), NULL, sizeof(DeferredLightingVertexConstantBuffer), true);
    m_genericLightingConstantBuffer = device->CreateConstantBuffer(ResourceName("lightingPCB"), NULL, (UINT)device->GetLightingPixelConstantBufferSize(), true);

    TextureSamplerSetup samplerSetup;
    m_textureSampler = device->CreateTextureSampler(samplerSetup, 1);

    // create shaders & vertex buffer
    for(unsigned int i = 0; i < num_LightingPixelShader; ++i)
    {
        LightingShader& lightingShader = m_lightingShader[i];

        ShaderCodeSetup vertexSetup(ShaderType_Vert, "DeferredLightingVertex.hlsl", nullptr, true);
        ShaderCodeSetup pixelSetup(ShaderType_Frag, "DeferredLightingPixel.hlsl", nullptr, true);

        vertexSetup.AddDefine("LIGHTING", "1");
        pixelSetup.AddDefine("LIGHTING", "1");

        vertexSetup.AddDefine("DIFFUSE_LIGHTING", "1");
        pixelSetup.AddDefine("DIFFUSE_LIGHTING", "1");

        vertexSetup.AddDefine("SPECULAR_LIGHTING", "1");
        pixelSetup.AddDefine("SPECULAR_LIGHTING", "1");

        switch (i)
        {
        case LightingPixelShader_Global:
            vertexSetup.AddDefine("AMBIENT_LIGHTING", "1");
            pixelSetup.AddDefine("AMBIENT_LIGHTING", "1");

            m_pixelShaderLightingConfig[i] = globalLightingConfig;
            break;

        case LightingPixelShader_SingleDirectional:
            m_pixelShaderLightingConfig[i].AddDirLight();
            break;

        case LightingPixelShader_SinglePoint:
        case LightingPixelShader_SinglePointHuge:
            #ifdef OPT_LIGHT_STENCIL
            vertexSetup.AddDefine("WORLD_SPACE", "1");
            pixelSetup.AddDefine("WORLD_SPACE", "1");
            #endif

            m_pixelShaderLightingConfig[i].AddPointLight();
            break;
        }

        m_pixelShaderLightingConfig[i].SetCustomConstantBuffer(m_genericLightingConstantBuffer);

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup, &m_pixelShaderLightingConfig[i]));
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup, &m_pixelShaderLightingConfig[i]));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(DirectX::XMFLOAT3));

        lightingShader.m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
        lightingShader.m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

        #ifdef OPT_LIGHT_STENCIL
        if (i == LightingPixelShader_SinglePoint || i == LightingPixelShader_SinglePointHuge)
        {
            int subdiv = (i == LightingPixelShader_SinglePointHuge) ? HugeLightSubDiv : LightSubdiv;
            size_t numVertexBytes;
            float* vertices = UnitSphere::CreateSphereVertices(subdiv, subdiv, false, lightingShader.m_numVertices, false, numVertexBytes);

            lightingShader.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), vertices, (UINT)numVertexBytes, (UINT)lightingShader.m_numVertices, layout.get(), false);

            delete[] vertices;
        }
        else
        #endif
        {
            lightingShader.m_numVertices = ARRAY_SIZE(s_quadVertexBuffer);
            lightingShader.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), s_quadVertexBuffer, sizeof(DirectX::XMFLOAT3), ARRAY_SIZE(s_quadVertexBuffer), layout.get(), false);
        }
    }

    {
        DepthStencilStateSetup dsMainSetup;
        dsMainSetup.m_stencilWrite = true;
        m_mainSceneDepthStencilState = device->CreateDepthStencilState(ResourceName("DeferredMainRenderDSS"), dsMainSetup);
    }

    {
        DepthStencilStateSetup dsUnlitSetup;
        dsUnlitSetup.m_stencilTest = true;
        m_unlitDepthStencilState = device->CreateDepthStencilState(ResourceName("UnlitDSS"), dsUnlitSetup);
    }

    {
        DepthStencilStateSetup dsLightSetup;
        dsLightSetup.m_stencilTest = true;
        dsLightSetup.m_depthWrite = false;
        m_lightingDepthStencilState = device->CreateDepthStencilState(ResourceName("LightingDSS"), dsLightSetup);
    }

    BlendStateSetup blendSetup;
    blendSetup.AdditiveBlend = true;
    m_additiveBlend = device->CreateBlendState(ResourceName("DeferredAdditiveBS"), blendSetup);

    // lighting stuff...
    {
        DepthStencilStateSetup dsSetup;
        dsSetup.m_lightPass1 = true;

        m_lightPass1DSS = device->CreateDepthStencilState(ResourceName("lightPass1DSS"), dsSetup);
    }

    {
        DepthStencilStateSetup dsSetup;
        dsSetup.m_lightPass2 = true;

        m_lightPass2DSS = device->CreateDepthStencilState(ResourceName("lightPass2DSS"), dsSetup);
    }

    {
        BlendStateSetup bsSetup;
        bsSetup.WriteMask = 0;

        m_lightPass1BS = device->CreateBlendState(ResourceName("lightPass1BS"), bsSetup);
    }

    RasteriserStateSetup rsSetup;
    rsSetup.m_cullMode = CullMode_Back; // cull back faces (ie. draw front faces)
    m_lightPass1RS = device->CreateRasteriserState(ResourceName("lightPass1RS"), rsSetup);

    rsSetup.m_cullMode = CullMode_Front; // cull front faces (ie. draw back faces)
    m_lightPass2RS = device->CreateRasteriserState(ResourceName("lightPass2RS"), rsSetup);
}

DeferredLighting::~DeferredLighting()
{
    delete m_lightPass1RS;
    delete m_lightPass2RS;
    delete m_lightPass1DSS;
    delete m_lightPass2DSS;
    delete m_lightPass1BS;

    delete m_additiveBlend;

    delete m_mainSceneDepthStencilState;
    delete m_unlitDepthStencilState;
    delete m_lightingDepthStencilState;

    for (unsigned int i = 0; i < num_LightingPixelShader; ++i)
    {
        delete m_lightingShader[i].m_vertexShader;
        delete m_lightingShader[i].m_pixelShader;
        delete m_lightingShader[i].m_vertexBuffer;
    }

    delete m_textureSampler;

    delete m_genericLightingConstantBuffer;
    delete m_deferredLightingPixelConstantBuffer;
    delete m_deferredLightingVertexConstantBuffer;

    TextureManager::Free(m_targetDiffuse);
    TextureManager::Free(m_targetSpecular);
    TextureManager::Free(m_targetNormal);
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    TextureManager::Free(m_targetPosition1);
    TextureManager::Free(m_targetPosition2);
    #endif
}

void DeferredLighting::RebuildShaders(Device* device)
{
    for (unsigned int i = 0; i < num_LightingPixelShader; ++i)
    {
        LightingShader& lightingShader = m_lightingShader[i];

        device->RecompileShaders(
            &lightingShader.m_vertexShader,
            &lightingShader.m_pixelShader,
            &m_pixelShaderLightingConfig[i]);
    }
}

void DeferredLighting::SetPerFrameDeferredConstants(Camera* camera, const DirectX::XMFLOAT4* clearColour)
{
    DirectX::XMMATRIX matInvProj = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetProjMatrix()));

    m_lightingCamera = camera;

    {
        Device::ConstantBufferMapHelper<DeferredLightingVertexConstantBuffer> helper(m_device, m_deferredLightingVertexConstantBuffer);
        DeferredLightingVertexConstantBuffer* cb = helper.GetData();

        cb->m_matInvProjection = matInvProj;
    }

    {
        Device::ConstantBufferMapHelper<DeferredLightingPixelConstantBuffer> helper(m_device, m_deferredLightingPixelConstantBuffer);
        DeferredLightingPixelConstantBuffer* cb = helper.GetData();

        cb->m_matInvProjection = matInvProj;
    }
}

void DeferredLighting::SetupMainPass(Texture* depthStencilTexture)
{
    m_device->PushDebugEvent("Deferred render");

    // clear all buffers to sensible defaults
    float specularClearColour[4] = { 0, 0, 0, 1 };
    float normalClear[4] = { 0.5f, 0.5f, 1.0f, 1.0f }; // see PackNormal() in Lighting.hlsl

    m_device->ClearRenderTarget(m_targetDiffuse, NULL); // explicitly clear diffuse to clear colour
    m_device->ClearRenderTarget(m_targetSpecular, specularClearColour);
    m_device->ClearRenderTarget(m_targetNormal, normalClear);

    // clear any old resources (eg. which might have been referencing the depth buffer)
    m_device->ClearShaderResources();

    // set render targets
    Texture* mrt[] =
    {
        m_targetDiffuse,
        m_targetSpecular,
        m_targetNormal,
        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        m_targetPosition1,
        #endif
    };

    m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), depthStencilTexture);

    // push stencil state so we write S=0x80 wherever geometry is rendered
    m_device->PushDepthStencilState(m_mainSceneDepthStencilState, 0x80);
}

void DeferredLighting::ApplyLighting(Texture* lightTarget, Texture* depthStencilTexture)
{
    m_device->PopDepthStencilState();
    m_device->PopDebugEvent();
    m_device->PushDebugEvent("Deferred lighting");

    // set back buffer as target
    // nb. set depthstencil to null to 
    Texture* mrt[] =
    {
        lightTarget,
        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        m_targetPosition2,
        #endif
    };

    // nb. set readOnlyDepthStencil flag, which allows us to read from it in the shader
    // also use it for stencil testing (otherwise dx rejects the input, as its also an output)
    m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), depthStencilTexture, true);

    //
    m_device->SetTopology(DeviceTopology_TriStrip);

    // render unlit geometry, eg. cleared background and skybox: pixels where ((S & 0x80) == 0)
    {
        ScopedDebugEvent marker(m_device, "Unlit");

        m_device->SetPixelShaderResource(0, m_targetDiffuse, m_textureSampler);

        m_device->PushDepthStencilState(m_unlitDepthStencilState, 0x00);
        m_device->RenderFullScreenShader(Device::FullScreenShader_Copy);
        m_device->PopDepthStencilState();
    }

    // start lighting: light pixels where ((S & 0x80) == 0x80)
    m_device->PushDepthStencilState(m_lightingDepthStencilState, 0x80);

    // setup source textures (see DeferredLightingPixel.hlsl texture definitions)
    m_device->SetPixelShaderResource(0, m_targetDiffuse, m_textureSampler);
    m_device->SetPixelShaderResource(1, m_targetSpecular, m_textureSampler);
    m_device->SetPixelShaderResource(2, m_targetNormal, m_textureSampler);
    m_device->SetPixelShaderResource(3, depthStencilTexture, m_textureSampler);

    // set constant buffers
    m_device->SetVertexConstantBuffer(0, m_deferredLightingVertexConstantBuffer);
    m_device->SetPixelConstantBuffer(0, m_deferredLightingPixelConstantBuffer);

    // set shaders and vertex buffer
    // render fullscreen quad (with uv coordinates calculated from view position)
    {
        ScopedDebugEvent marker(m_device, "Global lights");

        m_device->SetVertexShader(m_lightingShader[LightingPixelShader_Global].m_vertexShader);
        m_device->SetPixelShader(m_lightingShader[LightingPixelShader_Global].m_pixelShader);
        m_device->SetVertexBuffer(m_lightingShader[LightingPixelShader_Global].m_vertexBuffer);

        m_device->Draw(4, 0);
    }

    // render additional lights
    {
        ScopedDebugEvent marker(m_device, "Deferred lights");

        #ifdef OPT_LIGHT_SCISSOR
        bool useScissor = true;
        #else
        bool useScissor = false;
        #endif

        m_device->PushBlendState(m_additiveBlend); // nb. this will confuse the output of DEFERRED_LIGHTING_DEBUG_POS_BUFFER

        #ifdef OPT_LIGHT_STENCIL // moving this out of the inner loop saves state changes
        m_device->PushRasteriserState(m_lightPass1RS);
        m_device->PushDepthStencilState(m_lightPass1DSS, 0x80 | 0x40);
        #endif

        // sort lights by type, using 'lastShader' we can avoid repeatedly setting the shader etc in the inner loop
        struct LightTypeSortHelper
        {
            static LightingPixelShaders GetShaderForLight(const Light* light)
            {
                if (light->m_isPoint == false)
                    return LightingPixelShader_SingleDirectional;
                else if (light->m_radius < 500.0f)
                    return LightingPixelShader_SinglePoint;
                else
                    return LightingPixelShader_SinglePointHuge;
            }

            static int Compare(const void* p1, const void* p2)
            {
                const Light* l1 = (const Light*)p1;
                const Light* l2 = (const Light*)p2;

                return GetShaderForLight(l2) - GetShaderForLight(l1);
            }
        };
        std::qsort(&m_deferredLights[0], m_numDeferredLights, sizeof(m_deferredLights[0]), LightTypeSortHelper::Compare);

        LightingPixelShaders lastShader = num_LightingPixelShader;
        const Light* currLight = &m_deferredLights[0];
        const Light* tailLight = &m_deferredLights[m_numDeferredLights];

        for (; currLight < tailLight; ++currLight)
        {
            LightingPixelShaders shader = LightTypeSortHelper::GetShaderForLight(currLight);
            LightingShader& lightingShader = m_lightingShader[shader];

            m_device->SetGlobalLights(DirectX::XMFLOAT3(0, 0, 0), currLight, 1, &m_pixelShaderLightingConfig[shader], useScissor);

            if (shader != lastShader)
            {
                m_device->SetVertexShader(lightingShader.m_vertexShader);
                m_device->SetPixelShader(lightingShader.m_pixelShader);
                m_device->SetVertexBuffer(lightingShader.m_vertexBuffer);

                lastShader = shader;
            }

            #ifdef OPT_LIGHT_STENCIL
            if (currLight->m_isPoint)
            {
                float scale = currLight->m_radius * LightRadiusMultiplier;
                DirectX::XMMATRIX sphereMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
                sphereMatrix *= DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3((const DirectX::XMFLOAT3*)&currLight->m_vector));

                // set cb0 again, with additional stuff for points
                DeferredLightingVertexConstantBuffer* cb = (DeferredLightingVertexConstantBuffer*)m_device->Map(m_deferredLightingVertexConstantBuffer);
                cb->m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, m_lightingCamera->GetProjMatrix()));
                cb->m_matWorldView = DirectX::XMMatrixTranspose(sphereMatrix * m_lightingCamera->GetViewMatrix());
                cb->m_matProjection = DirectX::XMMatrixTranspose(m_lightingCamera->GetProjMatrix());
                m_device->Unmap(m_deferredLightingVertexConstantBuffer);
                m_device->SetVertexConstantBuffer(0, m_deferredLightingVertexConstantBuffer);

                // render front faces
                m_device->PushDebugEvent("Front");
                m_device->PushBlendState(m_lightPass1BS);
                m_device->Draw((UINT)lightingShader.m_numVertices, 0);
                m_device->PopBlendState();
                m_device->PopDebugEvent();

                // render rear faces
                // nb. although we've turned off depth writes, this will still write to m_targetPosition2 (our debug reconstructed position buffer)
                m_device->PushDebugEvent("Back");
                m_device->PushRasteriserState(m_lightPass2RS);
                m_device->PushDepthStencilState(m_lightPass2DSS, 0x80);
                m_device->Draw((UINT)lightingShader.m_numVertices, 0);
                m_device->PopDepthStencilState();
                m_device->PopRasteriserState();
                m_device->PopDebugEvent();
            }
            else
            #endif
            {
                m_device->Draw((UINT)lightingShader.m_numVertices, 0);
            }
        }

        #ifdef OPT_LIGHT_STENCIL
        m_device->PopDepthStencilState();
        m_device->PopRasteriserState();
        #endif

        m_device->PopBlendState();

        // restore original set of global lights for transparent pass
        m_device->RestoreGlobalLightingConstantBuffer();
    }

    m_device->SetDefaultScissor();

    //
    m_device->PopDepthStencilState();

    //
    m_device->PopDebugEvent();

    // restore the zbuffer
    m_device->ClearShaderResources();
}

// TODO: fix decl order
void DeferredLighting::SetDeferredLights(const Light* lights, const size_t numLights)
{
    size_t numLightsClipped = std::min(numLights, MaxDeferredLights);

    memcpy(m_deferredLights, lights, sizeof(Light) * numLightsClipped);
    m_numDeferredLights = numLightsClipped;
}
