#include "stdafx.h"
#include "Feature/DeferredLighting.h"
#include "Texture/Texture.h"
#include "Texture/TextureSampler.h"
#include "Shader/ShaderCodeSetup.h"
#include "Shader/ShaderCode.h"
#include "Shader/PixelShader.h"
#include "Shader/VertexShader.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/ConstantBuffer.h"
#include "State/DepthStencilState.h"
#include "State/BlendState.h"
#include "Feature/FullScreenEffect.h"
#include "Camera.h"
#include "Device.h"
#include "DeviceOptions.h"

DeferredLighting::DeferredLighting(Device* device, const LightingConfig& lightingConfig)
    :   m_device(device)
{
    m_numDeferredLights = 0;

    m_targetDiffuse = device->CreateRenderTarget(ResourceName("DeferredDiffuse"), device->GetWidth(), device->GetHeight());
    m_targetSpecular = device->CreateRenderTarget(ResourceName("DeferredSpecular"), device->GetWidth(), device->GetHeight());
    m_targetNormal = device->CreateRenderTarget(ResourceName("DeferredNormal"), device->GetWidth(), device->GetHeight());
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    m_targetLinearDepth = device->CreateRenderTarget(ResourceName("Depth"), device->GetWidth(), device->GetHeight());
    #endif
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    m_targetPosition1 = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredPos1"), m_width, m_height);
    m_targetPosition2 = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredPos2"), m_width, m_height);
    #endif

    m_lightingPixelConstantBuffer = device->CreateConstantBuffer(std::string("lightingPCB"), NULL, sizeof(DeferredLightingPixelConstantBuffer), true);
    m_lightingVertexConstantBuffer = device->CreateConstantBuffer(std::string("lightingVCB"), NULL, sizeof(DeferredLightingVertexConstantBuffer), true);
    m_clearPixelConstantBuffer = device->CreateConstantBuffer(std::string("clearPCB"), NULL, sizeof(ClearPixelConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    m_textureSampler = device->CreateTextureSampler(samplerSetup);

    // create shaders & vertex buffer
    {
        ShaderCodeSetup vertexSetup(ShaderType_Vertex, "DeferredLightingVertex.hlsl", true);
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "DeferredLightingPixel.hlsl", true);

        vertexSetup.AddDefine("LIGHTING", "1");
        pixelSetup.AddDefine("LIGHTING", "1");

        vertexSetup.AddDefine("DIFFUSE_LIGHTING", "1");
        pixelSetup.AddDefine("DIFFUSE_LIGHTING", "1");

        vertexSetup.AddDefine("SPECULAR_LIGHTING", "1");
        pixelSetup.AddDefine("SPECULAR_LIGHTING", "1");

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(FullScreenEffect::QuadVertex)); // nb. we'll fill in the data later

        m_lightingVertexShader = device->CreateVertexShader(vertexShaderCode.get());

        {
            LightingConfig& lightConfig = m_pixelShaderLightingConfig[LightingPixelShader_SingleDirectional];
            lightConfig.AddDirLight();

            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup, &lightConfig));
            m_lightingPixelShader[LightingPixelShader_SingleDirectional] = device->CreatePixelShader(pixelShaderCode.get());
        }

        {
            LightingConfig& lightConfig = m_pixelShaderLightingConfig[LightingPixelShader_SinglePoint];
            lightConfig.AddPointLight();

            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup, &lightConfig));
            m_lightingPixelShader[LightingPixelShader_SinglePoint] = device->CreatePixelShader(pixelShaderCode.get());
        }

        pixelSetup.AddDefine("AMBIENT_LIGHTING", "1");

        {
            m_pixelShaderLightingConfig[LightingPixelShader_Global] = lightingConfig;

            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));
            m_lightingPixelShader[LightingPixelShader_Global] = device->CreatePixelShader(pixelShaderCode.get());
        }


        m_lightingVertexBuffer = device->CreateVertexBuffer(ResourceName("LightingVB"), FullScreenEffect::s_quadVertexBuffer, (UINT)layout->GetStructSize(), FullScreenEffect::QuadVertex::Num, layout.get(), true);
        assert(layout->GetStructSize() * FullScreenEffect::QuadVertex::Num == sizeof(FullScreenEffect::s_quadVertexBuffer));
    }

    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    #else
    {
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "ClearPixelShader.hlsl", true);
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));
        m_clearPixelShader = device->CreatePixelShader(pixelShaderCode.get());
    }
    #endif

    DepthStencilStateSetup dsMainSetup;
    dsMainSetup.m_stencilWrite = true;
    m_mainSceneDepthStencilState = device->CreateDepthStencilState(ResourceName("DeferredMainRenderDSS"), dsMainSetup);

    DepthStencilStateSetup dsLightSetup;
    dsLightSetup.m_stencilTest = true;
    dsLightSetup.m_depthWrite = false;
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    m_lightingDepthStencilState = device->CreateDepthStencilState(ResourceName("LightingDSS"), dsLightSetup);
    #else
    m_backgroundClearDepthStencilState = device->CreateDepthStencilState(ResourceName("BackgroundClearRenderDSS"), dsLightSetup);
    #endif

    BlendStateSetup blendSetup;
    blendSetup.AdditiveBlend = true;
    m_additiveBlend = device->CreateBlendState(ResourceName("DeferredAdditiveBS"), blendSetup);
}

DeferredLighting::~DeferredLighting()
{
    delete m_additiveBlend;

    delete m_mainSceneDepthStencilState;
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    delete m_lightingDepthStencilState;
    #else
    delete m_backgroundClearDepthStencilState;
    #endif

    delete m_lightingVertexBuffer;
    delete m_lightingVertexShader;
    for (unsigned int i = 0; i < num_LightingPixelShader; ++i)
        delete m_lightingPixelShader[i];

    delete m_textureSampler;

    delete m_lightingPixelConstantBuffer;
    delete m_lightingVertexConstantBuffer;

    delete m_clearPixelConstantBuffer;
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    #else
    delete m_clearPixelShader;
    #endif

    delete m_targetDiffuse;
    delete m_targetSpecular;
    delete m_targetNormal;
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    delete m_targetLinearDepth;
    #endif
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    delete m_targetPosition1;
    delete m_targetPosition2;
    #endif
}

void DeferredLighting::SetPerFrameDeferredConstants(Camera* camera, const DirectX::XMFLOAT4* clearColour)
{
    m_lightingCamera = camera;

    float zNear, zFar;
    camera->GetZExtents(zNear, zFar);

    {
        Device::ConstantBufferMapHelper<DeferredLightingVertexConstantBuffer> helper(m_device, m_lightingVertexConstantBuffer);
        DeferredLightingVertexConstantBuffer* cb = helper.GetData();

        cb->m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetPerspectiveMatrix()));
    }

    {
        Device::ConstantBufferMapHelper<DeferredLightingPixelConstantBuffer> helper(m_device, m_lightingPixelConstantBuffer);
        DeferredLightingPixelConstantBuffer* cb = helper.GetData();

        // calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
        cb->m_depthPlanes.x = zFar / (zFar - zNear);
        cb->m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

        cb->m_viewZ = zNear;

        cb->m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetPerspectiveMatrix()));
    }

    {
        Device::ConstantBufferMapHelper<ClearPixelConstantBuffer> helper(m_device, m_clearPixelConstantBuffer);
        ClearPixelConstantBuffer* cb = helper.GetData();

        cb->m_clearColour = DirectX::XMLoadFloat4(clearColour);
    }
}

void DeferredLighting::SetupMainPass(Texture* depthStencilTexture)
{
    m_device->PushDebugEvent("Deferred render");

    m_device->ClearShaderResources();

    Texture* mrt[] =
    {
        m_targetDiffuse,
        m_targetSpecular,
        m_targetNormal,
        #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
        m_targetLinearDepth,
        #endif
        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        m_deferred.m_targetPosition1,
        #endif
    };

    m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), depthStencilTexture);

    // push stencil state so we write S=1 wherever geometry is rendered
    m_device->PushDepthStencilState(m_mainSceneDepthStencilState, 0xff);
}

void DeferredLighting::ApplyLighting(Texture* defaultTargetView, Texture* depthStencilTexture)
{
    m_device->PopDepthStencilState();
    m_device->PopDebugEvent();
    m_device->PushDebugEvent("Deferred lighting");

    // set back buffer as target
    // nb. set depthstencil to null to 
    Texture* mrt[] =
    {
        defaultTargetView,
        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        m_targetPosition2->m_renderTargetView,
        #endif
    };
    m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    // clear the back buffer to the clear colour
    m_device->Clear(true);

    // nb. we CANNOT use the stencil buffer if we're using the default dx depth buffer
    // as we read from it in the shader - by dx rules this means it's an input and output, which is invalid
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    m_device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), depthStencilTexture);

    // start lighting (light pixels where S=1)
    m_device->PushDepthStencilState(m_lightingDepthStencilState, 255);
    #endif

    // setup source textures (see DeferredLightingPixel.hlsl texture definitions)
    m_device->SetShaderResource(0, m_targetDiffuse, m_textureSampler);
    m_device->SetShaderResource(1, m_targetSpecular, m_textureSampler);
    m_device->SetShaderResource(2, m_targetNormal, m_textureSampler);
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    m_device->SetShaderResource(3, m_targetLinearDepth, m_textureSampler);
    #else
    m_device->SetShaderResource(3, depthStencilTexture, m_textureSampler);
    #endif

    // set constant buffers
    m_device->SetVertexConstantBuffer(0, m_lightingVertexConstantBuffer);
    m_device->SetPixelConstantBuffer(0, m_lightingPixelConstantBuffer);

    // set shaders and vertex buffer
    m_device->SetVertexShader(m_lightingVertexShader);
    m_device->SetPixelShader(m_lightingPixelShader[LightingPixelShader_Global]);
    m_device->SetVertexBuffer(m_lightingVertexBuffer);

    // render fullscreen quad (with uv coordinates calculated from view position)
    m_device->SetTopology(Device::Topology_TriStrip);

    {
        ScopedDebugEvent marker(m_device, "Global");

        m_device->Draw(4, 0);
    }

    // render additional lights
    {
        ScopedDebugEvent marker(m_device, "Deferred lights");

        const Light* currLight = &m_deferredLights[0];
        const Light* tailLight = &m_deferredLights[m_numDeferredLights];

        m_device->PushBlendState(m_additiveBlend);
        for (; currLight < tailLight; ++currLight)
        {
            LightingPixelShaders shader = currLight->m_isPoint ?
                LightingPixelShader_SinglePoint :
                LightingPixelShader_SingleDirectional;
            m_device->SetPixelShader(m_lightingPixelShader[shader]);

            m_device->SetGlobalLights(DirectX::XMFLOAT3(0, 0, 0), &currLight, 1, &m_pixelShaderLightingConfig[shader], true);
            m_device->Draw(4, 0);
        }
        m_device->PopBlendState();
    }

    m_device->SetDefaultScissor();

    //
    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    m_device->PopDepthStencilState();
    #endif

    //
    m_device->PopDebugEvent();

    // restore the zbuffer
    m_device->ClearShaderResources();
    m_device->SetDefaultRenderTargets();

    #ifdef DEFERRED_LIGHTING_SEPARATE_LINEAR_DEPTH_BUFFER
    #else
    m_device->PushDepthStencilState(m_backgroundClearDepthStencilState, 0);

    // debug: clear pixels where S=0 (ie. anything we haven't written to during the main pass)
    m_device->PushDebugEvent("Clear unused background");

    m_device->SetPixelConstantBuffer(0, m_clearPixelConstantBuffer);
    m_device->SetPixelShader(m_clearPixelShader);

    m_device->Draw(4, 0);

    m_device->PopDepthStencilState();
    #endif

    m_device->PopDebugEvent();
}

// TODO: fix decl order
void DeferredLighting::SetDeferredLights(const Light* lights, const size_t numLights)
{
    size_t numLightsClipped = min(numLights, MaxDeferredLights);

    memcpy(m_deferredLights, lights, sizeof(Light) * numLightsClipped);
    m_numDeferredLights = numLightsClipped;
}
