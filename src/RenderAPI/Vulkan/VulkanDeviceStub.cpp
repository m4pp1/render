// functions from dx11 awaiting implementation (or deprecation)

#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "Renderer/Mesh/Mesh.h" // DEP_TODO: 
#include "Renderer/Mesh/UnitSphere.h" // DEP_TODO: 
#include "System/Log.h"

#if 0 // leaving remnants for now
Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, RenderTargetFormat format)
{
    /*DXGI_FORMAT dxFormat;
    bool applySRGB = true;

    switch (format)
    {
    case RenderTargetFormat_BackBufferCompatible:
    {
    D3D11_RENDER_TARGET_VIEW_DESC desc;
    m_backBuffer->m_renderTargetView->GetDesc(&desc);

    dxFormat = desc.Format;
    }
    break;

    case RenderTargetFormat_ARGB_Float:
    #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
    dxFormat = DXGI_FORMAT_R32G32B32A32_FLOAT;
    #else
    dxFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
    #endif
    break;

    case RenderTargetFormat_ARGB_U8:
    case RenderTargetFormat_ARGB_U8_Linear:
    dxFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    applySRGB = (format != RenderTargetFormat_ARGB_U8_Linear);
    break;

    case RenderTargetFormat_R_Float:
    #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
    dxFormat = DXGI_FORMAT_R32_FLOAT;
    #else
    dxFormat = DXGI_FORMAT_R16_FLOAT;
    #endif
    break;

    case RenderTargetFormat_R_U8_Linear:
    dxFormat = DXGI_FORMAT_R8_UNORM;
    applySRGB = false; // there is no non-linear (SRGB) version
    break;

    default:
    assert(0);
    break;
    }

    if (applySRGB)
    dxFormat = SRGBiseFormat(dxFormat);

    return InternalCreateRenderTarget(debugName, width, height, dxFormat);*/return NULL;
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    /*
    // Texture (nb. compatible formats cribbed from http://www.gamedev.net/topic/604931-directx-11-depth-stencil/)
    D3D11_TEXTURE2D_DESC desc;
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R24G8_TYPELESS;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = 0;

    ID3D11Texture2D* dxDstTexture;
    HRESULT hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
    assert(SUCCEEDED(hr));

    #ifdef DEBUG_USE_OBJECT_NAMES
    SetDebugObjectName(dxDstTexture, debugName.m_text);
    #endif

    // SRV
    D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
    srViewDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srViewDesc.TextureCube.MipLevels = desc.MipLevels;
    srViewDesc.TextureCube.MostDetailedMip = 0;

    ID3D11ShaderResourceView* dxShaderResourceView = NULL;
    hr = m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
    assert(SUCCEEDED(hr));

    // DSV
    D3D11_DEPTH_STENCIL_VIEW_DESC dsViewDesc;
    dsViewDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    dsViewDesc.Texture2D.MipSlice = 0;
    dsViewDesc.Flags = 0;

    ID3D11DepthStencilView* dxDepthStencilView = NULL;
    hr = m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilView);
    assert(SUCCEEDED(hr));

    // read only DSV (thanks MJP: https://www.gamedev.net/topic/589695-directx11-and-deferred-rendering/page-2#entry4747808)
    dsViewDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_DEPTH;
    ID3D11DepthStencilView* dxDepthStencilViewReadOnly = NULL;
    hr = m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilViewReadOnly);
    assert(SUCCEEDED(hr));

    //
    DX11DepthStencilTexture* deviceTexture = DX11DepthStencilTexture::Create(
    m_device, "DepthStencil",
    dxDstTexture,
    dxShaderResourceView,
    dxDepthStencilView, dxDepthStencilViewReadOnly,
    desc.Width, desc.Height,
    Texture::DepthBuffer);
    return deviceTexture;*/return NULL;
}
#endif

BlendState* Device::CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup)
{
    return /*DX11BlendState::Create(m_device, debugName, setup);*/NULL;
}

RasteriserState* Device::CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup)
{
    return /*DX11RasteriserState::Create(m_device, debugName, setup);*/NULL;
}

DepthStencilState* Device::CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup)
{
    return /*DX11DepthStencilState::Create(m_device, debugName, setup);*/NULL;
}

ConstantBuffer* Device::CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic)
{
    return /*DX11ConstantBuffer::Create(m_device, debugName, data, num, isDynamic);*/NULL;
}

VertexShader* Device::CreateVertexShader(ShaderCode* shaderCode, bool assertOnError)
{
    /*return DX11VertexShader::Create(m_device, shaderCode, assertOnError);*/return NULL;
}

PixelShader* Device::CreatePixelShader(ShaderCode* shaderCode, bool assertOnError)
{
    /*return DX11PixelShader::Create(m_device, shaderCode, assertOnError);*/return NULL;
}

void Device::RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef, LightingConfig* overrideLightingConfig)
{
    /*#ifdef DEBUG_ALLOW_SHADER_REBUILD
    DX11VertexShader* deviceVertexShader = (DX11VertexShader*)*vertexShaderRef;
    DX11PixelShader* devicePixelShader = (DX11PixelShader*)*pixelShaderRef;

    VertexShader* vertexShader = NULL;
    PixelShader* pixelShader = NULL;

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(deviceVertexShader->m_shaderCodeSetup, overrideLightingConfig, false));
    if (vertexShaderCode.get())
    vertexShader = CreateVertexShader(vertexShaderCode.get(), false);

    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(devicePixelShader->m_shaderCodeSetup, overrideLightingConfig, false));
    if (pixelShaderCode.get())
    pixelShader = CreatePixelShader(pixelShaderCode.get(), false);

    if (vertexShaderCode && pixelShaderCode)
    {
    delete *vertexShaderRef;
    delete *pixelShaderRef;

    *vertexShaderRef = vertexShader;
    *pixelShaderRef = pixelShader;
    }
    else
    {
    delete vertexShader;
    delete pixelShader;
    }
    #endif*/
}

void* Device::Map(ConstantBuffer* constantBuffer)
{
    /*DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    return MapGenericBuffer(deviceBuffer);*/return NULL;
}

void Device::Unmap(ConstantBuffer* constantBuffer)
{
    /*DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    UnmapGenericBuffer(deviceBuffer);*/
}

void Device::ClearRenderTarget(Texture* texture, float* clearColour4)
{
#if 0
    assert(texture->GetType() == Texture::RenderTarget);

    if (clearColour4 == NULL)
        clearColour4 = g_clearColour;

    DX11RenderTargetTexture* dxTexture = (DX11RenderTargetTexture*)texture;

#ifdef USE_SRGB
    float srgbClearColour4[4];
    bool srgbise = dxTexture->m_format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    if (srgbise)
    {
        srgbClearColour4[0] = SRGBiseChannel(clearColour4[0]);
        srgbClearColour4[1] = SRGBiseChannel(clearColour4[1]);
        srgbClearColour4[2] = SRGBiseChannel(clearColour4[2]);
        srgbClearColour4[3] = clearColour4[3];
        clearColour4 = srgbClearColour4;
    }
#endif

    m_immediateContext->ClearRenderTargetView(dxTexture->m_renderTargetView, clearColour4);
#endif
}

// TODO: this is excessive, we can split object from view/proj at the cost of an extra multiply in the vertex shader
void Device::BuildPerObjectVertexConstantBuffer(PerObjectVertexConstantBuffer* cb, const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    /*cb->m_world =
    XMMatrixTranspose(worldMatrix);

    cb->m_worldView =
    XMMatrixTranspose(
    worldMatrix *
    camera->GetViewMatrix());

    cb->m_worldViewProjection =
    XMMatrixTranspose(
    worldMatrix *
    camera->GetViewMatrix() *
    camera->GetProjMatrix());*/
}

bool m_debugWireframe = false; // TODO: this needs reimplementing in platform neutral code anyway

void Device::BeginScenePass(const SceneRenderPass sceneRenderPass)
{
    m_debugWireframe = (GetAsyncKeyState('Z') != 0); // TODO: move to start of frame, or something

    if (m_debugWireframe)
    {
        PipelineStateVariant wireframe;
        wireframe.m_forceWireframe = true;

        // TODO: if SceneRenderPass_SkyBox, we need to clear but also retain the clear values we'd have had at startup
        // failing that, we need to comment out 'hasSkyBox = true;' in render.cpp
        PushPipelineStateVariant(wireframe); 
    }
}

void Device::EndScenePass()
{
    if (m_debugWireframe)
        PopPipelineStateVariant();
}

void Device::RebuildAllShaders()
{
    Log("Rebuilding shaders...\n");

    Mesh::RebuildAllShaders(this);
}
