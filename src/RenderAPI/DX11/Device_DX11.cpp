// TOOO: should break context stuff out into own class, per d3d abstraction?

#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11VertexBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11IndexBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11ConstantBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11StructuredBuffer.h"
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11RenderTargetTexture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11DepthStencilTexture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11TextureSampler.h"
#include "RenderAPI/DX11/Derived/State/DX11BlendState.h"
#include "RenderAPI/DX11/Derived/State/DX11RasteriserState.h"
#include "RenderAPI/DX11/Derived/State/DX11DepthStencilState.h"
#include "RenderAPI/DX11/Derived/Pass/DX11RenderPass.h"
#include "RenderAPI/DX11/Derived/DX11ShaderCode.h"
#include "RenderAPI/DX11/Derived/DX11VertexShader.h"
#include "RenderAPI/DX11/Derived/DX11PixelShader.h"
#include "RenderAPI/DX11/Derived/DX11PipelineState.h"
#include "RenderAPI/DX11/Derived/DX11Material.h"
#include "RenderAPI/DX11/DX11Globals.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "RenderAPI/Core/ImageLoader/ImageArrayLoader.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/DeviceOptions.h"
#include "System/FileSystem.h"
#include <d3d11_1.h>

// where possible, device DEFINES should go in DeviceOptions.h, or DebugUtil/Options/* for debugs

#pragma comment(lib, "D3D11.lib")

extern PipelineStateVariantStack gGlobalPipelineVariantStack;

bool IsCompressedFormat(DXGI_FORMAT format)
{
    switch (format)
    {
    case DXGI_FORMAT_BC1_UNORM:
    case DXGI_FORMAT_BC3_UNORM:
    case DXGI_FORMAT_BC1_UNORM_SRGB:
    case DXGI_FORMAT_BC3_UNORM_SRGB:
    case DXGI_FORMAT_BC4_UNORM:
    case DXGI_FORMAT_BC7_UNORM:
    case DXGI_FORMAT_BC7_UNORM_SRGB:
        return true;
    }

    return false;
}

float SRGBiseChannel(float val)
{
#ifdef USE_SRGB
    #if 1
    const float gamma = 2.2f;
    return powf(val, gamma);
    #else
    // SRGB is not exactly gamma 2.2
    // from https://gamedevdaily.io/the-srgb-learning-curve-773b7f68cf7a#.wi26yjg8t
    // apparently this is what D3DX_FLOAT_to_SRGB does
    // haha, this looks worse - the clear colour comes out too bright
    if (val < 0.0031308f)
        val *= 12.92f;
    else
        val = 1.055f * pow(val, 1.0f / 2.4f) - 0.055f;
    return val;
    #endif
#else
    return val;
#endif
}

// tbh, i'm not certain about this one
// you'd think since the clear colour needs to go through it, that lighting would too
DirectX::XMFLOAT3 SRGBiseColour(const DirectX::XMFLOAT3& colour)
{
#if defined(USE_SRGB) && 0 // leaving this off as imo looks better without it and is simpler
    DirectX::XMFLOAT3 newCol;
    newCol.x = SRGBiseChannel(colour.x);
    newCol.y = SRGBiseChannel(colour.y);
    newCol.z = SRGBiseChannel(colour.z);
    return newCol;
#else
    return colour;
#endif
}

Device::Device(HWND hWnd, const unsigned int width, const unsigned int height, const LightingConfig& lightingConfig)
    :   m_width(width)
    ,   m_height(height)
    ,   m_lightingConfig(lightingConfig)
    ,   m_activeCamera(NULL)
{
    assert(!sm_device);
    sm_device = this;

    InitCommon();

    assert(m_lightingConfig.m_numLights < MaxLights);

    gDX11.Init(hWnd, width, height, this);

    //m_defaultViewVars.m_isClippingPass = false;
    //m_defaultViewVars.m_renderTargetTexture = NULL;
    //m_defaultViewVars.m_depthStencilTexture = m_mainDepthStencilTexture;
    //m_frameViewVars = &m_defaultViewVars; // startup fudge
}

Device::~Device()
{
    assert(m_initables.size() == 0);

    gDX11.Done();

    DoneCommon();

    assert(sm_device);
    sm_device = NULL;
}

Texture* Device::CreateTexture(const TextureSetup& setup)
{
    ImageArrayLoader arrayLoader(setup.m_filenames);
    ImageLoader::LoadResult& imageResult = arrayLoader.imageResult;

    // set format
    DXGI_FORMAT format;
    switch (imageResult.format)
    {
    case ImageLoader::R8G8B8A8_UNORM:       format = DXGI_FORMAT_R8G8B8A8_UNORM;    break;
    case ImageLoader::R8G8B8A8_SNORM:       format = DXGI_FORMAT_R8G8B8A8_SNORM;    break;
    case ImageLoader::BC1_RGBA_UNORM_BLOCK: format = DXGI_FORMAT_BC1_UNORM;         break;
    case ImageLoader::BC3_UNORM_BLOCK:      format = DXGI_FORMAT_BC3_UNORM;         break;
    case ImageLoader::BC4_UNORM_BLOCK:      format = DXGI_FORMAT_BC4_UNORM;         break;
    case ImageLoader::BC7_UNORM_BLOCK:      format = DXGI_FORMAT_BC7_UNORM;         break;
    default: assert(false);
    }

    // SRGB handling
#ifdef USE_SRGB
    if (setup.m_forceLinear == false)
        format = gDX11.SRGBiseFormat(format);
#endif

    bool generateMips = (imageResult.numMips == 1 && imageResult.IsCompressed() == false);

    // build desc
    D3D11_TEXTURE2D_DESC desc;
    desc.Width = (UINT)imageResult.width;
    desc.Height = (UINT)imageResult.height;
    desc.MipLevels = generateMips ? 0 : (UINT)imageResult.numMips;
    desc.ArraySize = (UINT)setup.m_filenames.size();
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = setup.m_isCubeMap ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0;

    // dx seems to want to read more than one element from subArray[], even if we're generating mips
    // so pad result.mipData with some tolerable data
    unsigned int writeMips = imageResult.numMips;
    if (generateMips)
    {
        // zero out all the offsets, we're only providing one image and offsets confuse CreateTexture2D
        for(unsigned int mip = 0; mip < imageResult.maxMips; ++mip)
            imageResult.mipData[mip].offset = 0;

        writeMips = imageResult.maxMips;
    }

    // use provided bitmaps
    std::vector<D3D11_SUBRESOURCE_DATA> subArray;
    for (unsigned int a = 0; a < desc.ArraySize; ++a)
    {
        for (unsigned int mip = 0; mip < writeMips; ++mip)
        {
            const ImageLoader::LoadResult::MipData& mipData = imageResult.mipData[mip];
            D3D11_SUBRESOURCE_DATA sub;

            sub.pSysMem = arrayLoader.allPixels + mipData.offset + (a * imageResult.allMipsSize);
            sub.SysMemPitch = (UINT)mipData.rowPitch;
            sub.SysMemSlicePitch = 0; // only for 3d images

            subArray.push_back(sub); // pretty sure we should increase MipLevels too
        }
    }

    // generate mipmaps if required (and possible)
    if (generateMips)
    {
        desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
        desc.MiscFlags |= D3D11_RESOURCE_MISC_GENERATE_MIPS;
    }

    // create texture
    ID3D11Texture2D* dxTexture;
    HRESULT hr = gDX11.m_device->CreateTexture2D(&desc, &subArray[0], &dxTexture);
    assert(SUCCEEDED(hr));

    SetDebugObjectName(dxTexture, setup.m_name);

#if 0
    // create shader resource view
    D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
    viewDesc.Format = desc.Format;

    UINT mipLevels = generateMips ? -1 : (UINT)desc.MipLevels;
    if (setup.m_isCubeMap)
    {
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
        viewDesc.TextureCube.MipLevels = mipLevels;
        viewDesc.TextureCube.MostDetailedMip = 0;
    }
    else if (desc.ArraySize > 1)
    {
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        viewDesc.Texture2DArray.MostDetailedMip = 0;
        viewDesc.Texture2DArray.MipLevels = mipLevels;
        viewDesc.Texture2DArray.FirstArraySlice = 0;
        viewDesc.Texture2DArray.ArraySize = desc.ArraySize;
    }
    else
    {
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        viewDesc.Texture2D.MostDetailedMip = 0;
        viewDesc.Texture2D.MipLevels = mipLevels;
    }

    ID3D11ShaderResourceView* dxView;
    hr = gDX11.m_device->CreateShaderResourceView(dxTexture, &viewDesc, &dxView);
    assert(SUCCEEDED(hr));
    SetDebugObjectName(dxView, setup.m_name);
#else
    UINT mipLevels = generateMips ? -1 : (UINT)desc.MipLevels;
#endif

    // TODO: move to ImageLoader
    UINT textureFlags = 0;
    if (imageResult.IsSNORM())
        textureFlags |= Texture::Flag_SNORM; 

    DX11Texture* deviceTexture = DX11Texture::Create(gDX11.m_device, setup.m_name, dxTexture, /*dxView, */desc.Width, desc.Height, 1, mipLevels, desc.ArraySize, format, setup.m_isCubeMap ? Texture::CubeMap : Texture::Texture2D, textureFlags);

    // generate mipmaps
    if (generateMips)
    {
        TextureViewData data;
        data.m_layerIndex = -1;
        data.m_mipIndex = -1; // not sure about this, i think it's the same as the above was

        const ID3D11ShaderResourceView* defaultSRV = deviceTexture->GetSRV(data);
        gDX11.m_immediateContext->GenerateMips(const_cast<ID3D11ShaderResourceView*>(defaultSRV));
    }

    return deviceTexture;
}

Texture* Device::CreateBackBufferRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    return gDX11.m_backBuffer; // ok?
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, DeviceRenderTargetFormat format, const unsigned int numMips, const unsigned int numLayers)
{
    DXGI_FORMAT dxFormat;
    bool applySRGB = true;

    switch (format)
    {
    case DeviceRenderTargetFormat_BackBufferCompatible:
        {
            D3D11_RENDER_TARGET_VIEW_DESC desc;
            TextureViewData viewData;
            viewData.m_mipIndex = 0;
            viewData.m_layerIndex = 0;

            gDX11.m_backBuffer->GetRTV(viewData)->GetDesc(&desc);

            dxFormat = desc.Format;
        }
        break;

    case DeviceRenderTargetFormat_ARGB_Float:
        #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
        dxFormat = DXGI_FORMAT_R32G32B32A32_FLOAT;
        #else
        dxFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
        #endif
        break;

    case DeviceRenderTargetFormat_ARGB_U8:
    case DeviceRenderTargetFormat_ARGB_U8_Linear:
        dxFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
        applySRGB = (format != DeviceRenderTargetFormat_ARGB_U8_Linear);
        break;

    case DeviceRenderTargetFormat_R_Float:
        #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
        dxFormat = DXGI_FORMAT_R32_FLOAT;
        #else
        dxFormat = DXGI_FORMAT_R16_FLOAT;
        #endif
        break;

    case DeviceRenderTargetFormat_R_U8_Linear:
        dxFormat = DXGI_FORMAT_R8_UNORM;
        applySRGB = false; // there is no non-linear (SRGB) version
        break;

    case DeviceRenderTargetFormat_RG_U8_Linear:
        dxFormat = DXGI_FORMAT_R8G8_UNORM;
        applySRGB = false; // there is no non-linear (SRGB) version
        break;

    case DeviceRenderTargetFormat_RG_U16_Linear:
        dxFormat = DXGI_FORMAT_R16G16_UINT; // should be UINT or UNORM?
        applySRGB = false; // there is no non-linear (SRGB) version
        break;

    case DeviceRenderTargetFormat_RG_U16_Float:
        dxFormat = DXGI_FORMAT_R16G16_FLOAT;
        applySRGB = false; // there is no non-linear (SRGB) version
        break;

    default:
        assert(0);
        break;
    }

    if (applySRGB)
        dxFormat = gDX11.SRGBiseFormat(dxFormat);

    return InternalCreateRenderTarget(debugName, width, height, depth, dxFormat, numMips, numLayers);
}

Texture* Device::InternalCreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, DXGI_FORMAT format, unsigned int numMips, unsigned int numLayers, ID3D11Texture2D* existingTexture, bool existingIsBackBuffer)
{
    // Texture
    ID3D11Resource* dxDstTexture = existingTexture;
    HRESULT hr;

    D3D11_USAGE usage = D3D11_USAGE_DEFAULT;
    UINT bindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    UINT cpuAccessFlags = 0;
    UINT miscFlags = 0;

    assert(numMips < TextureViewData::MaxMips);
    assert(numLayers < TextureViewData::MaxLayers);

    if (depth > 1)
    {
        assert(!existingTexture);
        assert(numLayers == 1); // don't think 3d arrays are valid

        D3D11_TEXTURE3D_DESC desc;
        desc.Width = width;
        desc.Height = height;
        desc.Depth = depth;
        desc.MipLevels = numMips;
        desc.Format = format;
        desc.Usage = usage;
        desc.BindFlags = bindFlags;
        desc.CPUAccessFlags = cpuAccessFlags;
        desc.MiscFlags = miscFlags;

        hr = gDX11.m_device->CreateTexture3D(&desc, NULL, (ID3D11Texture3D**)&dxDstTexture);
        assert(SUCCEEDED(hr));
    }
    else
    {
        if (existingTexture)
        {
            D3D11_TEXTURE2D_DESC desc;
            existingTexture->GetDesc(&desc);

            numMips = desc.MipLevels;
            numLayers = desc.ArraySize;
        }
        else
        {
            D3D11_TEXTURE2D_DESC desc;
            desc.Width = width;
            desc.Height = height;
            desc.MipLevels = numMips;
            desc.ArraySize = numLayers;
            desc.Format = format;
            desc.SampleDesc.Count = 1;
            desc.SampleDesc.Quality = 0;
            desc.Usage = usage;
            desc.BindFlags = bindFlags;
            desc.CPUAccessFlags = cpuAccessFlags;
            desc.MiscFlags = miscFlags;

            hr = gDX11.m_device->CreateTexture2D(&desc, NULL, (ID3D11Texture2D**)&dxDstTexture);
            assert(SUCCEEDED(hr));
        }
    }

#ifdef DEBUG_USE_OBJECT_NAMES
    SetDebugObjectName(dxDstTexture, debugName.m_text);
#endif

    /* SRV
    ID3D11ShaderResourceView* dxShaderResourceView = NULL;
    if (existingTexture && existingIsBackBuffer)
    {
        // back buffers aren't readable
    }
    else
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
        srViewDesc.Format = format;

        if (depth > 1)
        {
            srViewDesc.ViewDimension = (depth > 1) ? D3D11_SRV_DIMENSION_TEXTURE3D : D3D11_SRV_DIMENSION_TEXTURE2D;
            srViewDesc.TextureCube.MipLevels = numMips;
            srViewDesc.TextureCube.MostDetailedMip = 0;
        }
        else if (numArray > 1)
        {
            srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
            srViewDesc.Texture2DArray.MostDetailedMip = 0;
            srViewDesc.Texture2DArray.MipLevels = numMips;
            srViewDesc.Texture2DArray.FirstArraySlice = 0;
            srViewDesc.Texture2DArray.ArraySize = numArray;
        }
        else
        {
            srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srViewDesc.Texture2D.MipLevels = numMips;
            srViewDesc.Texture2D.MostDetailedMip = 0;
        }

        hr = gDX11.m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
        assert(SUCCEEDED(hr));
    }*/

    /* RTV
    D3D11_RENDER_TARGET_VIEW_DESC rtViewDesc;
    rtViewDesc.Format = format;
    if (depth > 1)
    {
        rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE3D;
        rtViewDesc.Texture3D.MipSlice = 0;
        rtViewDesc.Texture3D.FirstWSlice = 0;
        rtViewDesc.Texture3D.WSize = depth;
    }
    else if (numArray == 1)
    {
        rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        rtViewDesc.Texture2D.MipSlice = 0;
    }
    else
    {
        rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
        rtViewDesc.Texture2DArray.MipSlice = 0;
        rtViewDesc.Texture2DArray.FirstArraySlice = 0;
        rtViewDesc.Texture2DArray.ArraySize = 1;
    }

    ID3D11RenderTargetView* dxRenderTargetView[DX11RenderTargetTexture::RTVArraySize] = { 0 };

    for (uint32_t a = 0; a < numArray; ++a)
    {
        for (uint32_t m = 0; m < numMips; ++m)
        {
            size_t index = DX11RenderTargetTexture::MipAndArrayToIndex(m, a);

            hr = gDX11.m_device->CreateRenderTargetView(dxDstTexture, &rtViewDesc, &dxRenderTargetView[index]);
            assert(SUCCEEDED(hr));

            if (depth > 1)
                rtViewDesc.Texture3D.MipSlice++;
            else if (numArray == 1)
                rtViewDesc.Texture2D.MipSlice++;
            else
                rtViewDesc.Texture2DArray.MipSlice++;
        }
    
        if (numArray > 1)
        {
            rtViewDesc.Texture2DArray.MipSlice = 0;
            rtViewDesc.Texture2DArray.FirstArraySlice++;
        }
    }*/

    // 
#ifdef DEBUG_USE_OBJECT_NAMES
    std::string name = debugName.m_text;
#else
    std::string name = "RenderTarget";
#endif

    DX11RenderTargetTexture* deviceTexture = DX11RenderTargetTexture::Create(gDX11.m_device, name, dxDstTexture, /*dxShaderResourceView, dxRenderTargetView, */width, height, depth, numMips, numLayers, format, Texture::RenderTarget, existingIsBackBuffer);
    return deviceTexture;
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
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
    HRESULT hr = gDX11.m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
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

/*
    ID3D11ShaderResourceView* dxShaderResourceView = NULL;
    hr = gDX11.m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
    assert(SUCCEEDED(hr));
*/

    // read only stencil
    srViewDesc.Format = DXGI_FORMAT_X24_TYPELESS_G8_UINT;
    ID3D11ShaderResourceView* dxStencilView = NULL;
    hr = gDX11.m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxStencilView);
    assert(SUCCEEDED(hr));

    // DSV
    D3D11_DEPTH_STENCIL_VIEW_DESC dsViewDesc;
    dsViewDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    dsViewDesc.Texture2D.MipSlice = 0;
    dsViewDesc.Flags = 0;

    ID3D11DepthStencilView* dxDepthStencilView = NULL;
    hr = gDX11.m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilView);
    assert(SUCCEEDED(hr));

    // read only DSV (thanks MJP: https://www.gamedev.net/topic/589695-directx11-and-deferred-rendering/page-2#entry4747808)
    dsViewDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH;
    ID3D11DepthStencilView* dxDepthStencilViewReadOnly = NULL;
    hr = gDX11.m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilViewReadOnly);
    assert(SUCCEEDED(hr));

    // 
    DX11DepthStencilTexture* deviceTexture = DX11DepthStencilTexture::Create(
        gDX11.m_device, debugName.NameOrEmpty(),
        dxDstTexture, 
        /*dxShaderResourceView, */
        dxDepthStencilView, dxDepthStencilViewReadOnly, dxStencilView,
        desc.Width, desc.Height, DXGI_FORMAT_R24_UNORM_X8_TYPELESS,
        Texture::DepthBuffer);
    return deviceTexture;
}

Material* Device::CreateMaterial(PipelineState* pipeline, const MaterialSetup& setup)
{
    DX11PipelineState* devicePipeline = static_cast<DX11PipelineState*>(pipeline);

    ID3D11ShaderReflection* reflection[num_ShaderType];
    memset(reflection, 0, sizeof(reflection));
    for (size_t i = 0; i < num_ShaderType; ++i)
        reflection[i] = devicePipeline->Reflect((ShaderType)i);

    //MaterialSlots slots;
    //setup.LoadTexturesInto(slots);

    Material* ret = new DX11Material(this, setup, reflection);

    for (size_t i = 0; i < num_ShaderType; ++i)
        reflection[i]->Release();

    return ret;
}

TextureSampler* Device::CreateTextureSampler(const class TextureSamplerSetup& samplerSetup)
{
    return DX11TextureSampler::Create(gDX11.m_device, samplerSetup);
}

PipelineState* Device::_CreatePipelineState(const ResourceName& resourceName, const PipelineStateSetup& setup)
{
    return new DX11PipelineState(gDX11.m_device, resourceName, setup);
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    DX11PipelineState* devicePipelineState = (DX11PipelineState*)pipelineState;
    assert(devicePipelineState);
    devicePipelineState->Set(this, gDX11.m_immediateContext, gGlobalPipelineVariantStack);
}

RenderPass* Device::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
{
    return new DX11RenderPass(renderPassSetup);
}

void Device::BeginPass(RenderPass* renderPass)
{
    DX11RenderPass* deviceRenderPass = (DX11RenderPass*)renderPass;
    deviceRenderPass->Begin(this);
}

void Device::EndPass(RenderPass* renderPass)
{
    DX11RenderPass* deviceRenderPass = (DX11RenderPass*)renderPass;
    deviceRenderPass->End(this);
}

void Device::Attach()
{
    for (DeviceAttachable* attachable : m_attachables)
        attachable->Attach(this);

    gDX11.Attach();
}

void Device::Detach()
{
    gDX11.Detach();

    for (DeviceAttachable* attachable : m_attachables)
        attachable->Detach(this);
}

// semantics: https://msdn.microsoft.com/en-us/library/windows/desktop/bb509647(v=vs.85).aspx
VertexLayout* Device::CreateLayout(const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
{
    return DX11VertexLayout::Create(gDX11.m_device, setup, vertexShaderCode);
}

VertexBuffer* Device::CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, class VertexLayout* layout, const bool isDynamic)
{
    return DX11VertexBuffer::Create(gDX11.m_device, debugName, data, num, layout, isDynamic);
}

IndexBuffer* Device::CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num)
{
    return DX11IndexBuffer::Create(gDX11.m_device, debugName, data, num);
}

StructuredBuffer* Device::CreateStructuredBuffer(const ResourceName& debugName, const void* data, const GlobalBufferType bufferType, const UINT structSize, const UINT num, const bool isDynamic)
{
    DX11StructuredBuffer* dxBuffer = DX11StructuredBuffer::Create(gDX11.m_device, debugName, data, num, structSize, isDynamic);

    D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
    viewDesc.Format = DXGI_FORMAT_UNKNOWN;
    viewDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    viewDesc.Buffer.FirstElement = 0;
    viewDesc.Buffer.NumElements = num;

    ID3D11ShaderResourceView* dxView;
    HRESULT hr = gDX11.m_device->CreateShaderResourceView(dxBuffer->m_d3dBuffer, &viewDesc, &dxView);
    assert(SUCCEEDED(hr));
#ifdef DEBUG_USE_OBJECT_NAMES
    SetDebugObjectName(dxView, debugName.m_text);
#endif

    dxBuffer->m_shaderResourceView = dxView;

    return dxBuffer;
}

ShaderCode* Device::InternalCompile(const ShaderCodeSetup& setup, const ShaderDefineVector& engineDefines, bool assertOnError)
{
    return DX11ShaderCode::Create(gDX11.m_device, setup, engineDefines, assertOnError);
}

void* Device::Map(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
    return gDX11.MapGenericBuffer(deviceBuffer);
}

void Device::Unmap(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
    gDX11.UnmapGenericBuffer(deviceBuffer);
}

void* Device::Map(StructuredBuffer* structuredBuffer)
{
    DX11StructuredBuffer* deviceBuffer = (DX11StructuredBuffer*)structuredBuffer;
    return gDX11.MapGenericBuffer(deviceBuffer);
}

void Device::Unmap(StructuredBuffer* structuredBuffer)
{
    DX11StructuredBuffer* deviceBuffer = (DX11StructuredBuffer*)structuredBuffer;
    gDX11.UnmapGenericBuffer(deviceBuffer);
}

const size_t Device::GetMaterialUnformBufferHandle(Material* material, ShaderType shaderType, const char* name) const
{
    return static_cast<DX11Material*>(material)->GetUniformBufferHandle(shaderType, name);
}
    
void* Device::MapMaterialUniformBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    return static_cast<DX11Material*>(material)->MapUniformBuffer(this, shaderType, id);
}

void Device::UnmapMaterialUniformBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    static_cast<DX11Material*>(material)->UnmapUniformBuffer(this, shaderType, id);
}

const size_t Device::GetMaterialStorageBufferHandle(Material* material, ShaderType shaderType, const char* name) const
{
    return static_cast<DX11Material*>(material)->GetStorageBufferHandle(shaderType, name);
}

void* Device::MapMaterialStorageBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    return static_cast<DX11Material*>(material)->MapStructuredBuffer(this, shaderType, id);
}

void Device::UnmapMaterialStorageBuffer(Material* material, ShaderType shaderType, const size_t id)
{
    static_cast<DX11Material*>(material)->UnmapStructuredBuffer(this, shaderType, id);
}

// note: this doesn't do CopyTexture(), probably it should
Texture* Device::CreateStagingTextureToRead(Texture* srcTexture)
{
    HRESULT hres;

    DX11Texture* deviceSrcTexture = (DX11Texture*)srcTexture;
    ID3D11Resource* dxSrcResource = deviceSrcTexture->m_resource;

    ID3D11Texture2D* dxSrcTexture2D = NULL;
    hres = dxSrcResource->QueryInterface(__uuidof(ID3D11Texture2D), (LPVOID*)&dxSrcTexture2D);
    assert(SUCCEEDED(hres));

    assert(srcTexture->GetDepth() == 1);

    D3D11_TEXTURE2D_DESC desc = { 0 };
    dxSrcTexture2D->GetDesc(&desc);

    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.MiscFlags &= ~D3D11_RESOURCE_MISC_GENERATE_MIPS;

    ID3D11Texture2D* dxDstTexture2D = NULL;
    hres = gDX11.m_device->CreateTexture2D(&desc, NULL, &dxDstTexture2D);
    assert(SUCCEEDED(hres));

    std::string name = srcTexture->GetName();
    name.append("-stagingRead");

    Texture* dstTexture = DX11Texture::Create(gDX11.m_device, name, dxDstTexture2D, desc.Width, desc.Height, 1, desc.MipLevels, desc.ArraySize, deviceSrcTexture->m_dxgiFormat, Texture::StagingRead, srcTexture->GetFlags());

    dxSrcTexture2D->Release();

    return dstTexture;
}

Texture* Device::CreateStagingTextureToWrite(Texture* srcTexture)
{
    HRESULT hres;

    DX11Texture* deviceSrcTexture = (DX11Texture*)srcTexture;
    ID3D11Resource* dxSrcResource = deviceSrcTexture->m_resource;
    Texture* dstTexture;

    if (srcTexture->GetDepth() == 1)
    {
        ID3D11Texture2D* dxSrcTexture2D = NULL;
        hres = dxSrcResource->QueryInterface(__uuidof(ID3D11Texture2D), (LPVOID*)& dxSrcTexture2D);
        assert(SUCCEEDED(hres));

        D3D11_TEXTURE2D_DESC desc = { 0 };
        dxSrcTexture2D->GetDesc(&desc);

        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;

        ID3D11Texture2D* dxDstTexture2D = NULL;
        hres = gDX11.m_device->CreateTexture2D(&desc, NULL, &dxDstTexture2D);
        assert(SUCCEEDED(hres));

        std::string name = srcTexture->GetName();
        name.append("-stagingWrite");

        dstTexture = DX11Texture::Create(gDX11.m_device, name, dxDstTexture2D, desc.Width, desc.Height, 1, desc.MipLevels, desc.ArraySize, deviceSrcTexture->m_dxgiFormat, Texture::StagingWrite, srcTexture->GetFlags());

        dxSrcTexture2D->Release();
    }
    else
    {
        ID3D11Texture3D* dxSrcTexture3D = NULL;
        hres = dxSrcResource->QueryInterface(__uuidof(ID3D11Texture3D), (LPVOID*)& dxSrcTexture3D);
        assert(SUCCEEDED(hres));

        D3D11_TEXTURE3D_DESC desc = { 0 };
        dxSrcTexture3D->GetDesc(&desc);

        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;

        ID3D11Texture3D* dxDstTexture3D = NULL;
        hres = gDX11.m_device->CreateTexture3D(&desc, NULL, &dxDstTexture3D);
        assert(SUCCEEDED(hres));

        std::string name = srcTexture->GetName();
        name.append("-stagingWrite");

        dstTexture = DX11Texture::Create(gDX11.m_device, name, dxDstTexture3D, desc.Width, desc.Height, desc.Depth, desc.MipLevels, 1, deviceSrcTexture->m_dxgiFormat, Texture::StagingWrite, srcTexture->GetFlags());

        dxSrcTexture3D->Release();
    }

    return dstTexture;
}

void* Device::Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
    if (read)
        assert(texture->GetType() == Texture::StagingRead);
    else if (write)
        assert(texture->GetType() == Texture::StagingWrite);
    else
        assert(false);

    DX11Texture* nativeTexture = (DX11Texture*)texture;
    ID3D11Resource* resource = nativeTexture->m_resource;

    return InternalMap(resource, lod, read, write, rowPitch, depthPitch);
}

void* Device::InternalMap(ID3D11Resource* resource, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
    D3D11_MAP mapping = D3D11_MAP_READ_WRITE;
    if (read && !write)
        mapping = D3D11_MAP_READ; // only if DX11Texture::Type_Readable
    if (write && !read)
        mapping = /*D3D11_MAP_WRITE_DISCARD*/D3D11_MAP_WRITE; // tbh idk why D3D11_MAP_WRITE is preferable to D3D11_MAP_WRITE_DISCARD :S

    D3D11_MAPPED_SUBRESOURCE mappedResource = { 0 };
    HRESULT hr = gDX11.m_immediateContext->Map(resource, lod, mapping, 0, &mappedResource);
    assert(SUCCEEDED(hr));

    void* ret = mappedResource.pData;

    if (rowPitch)
        *rowPitch = mappedResource.RowPitch;

    if (depthPitch)
        *depthPitch = mappedResource.DepthPitch;

    return ret;
}

void Device::Unmap(Texture* texture, UINT lod)
{
    DX11Texture* nativeTexture = (DX11Texture*)texture;
    ID3D11Resource* resource = nativeTexture->m_resource;

    gDX11.m_immediateContext->Unmap(resource, lod);
}

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    PerObjectVertexConstantBuffer cb;

    gDX11.BuildPerObjectVertexConstantBuffer(&cb, worldMatrix, camera);

    return cb.m_worldViewProjection;
}

// tbh it's fairly weird to have this here, not in the window abstraction, but i'm replicating what i do in vulkan
void Device::BeginFrame()
{
    UINT newWidth, newHeight;
    if (!gDX11.IsWindowRectUpToDate(newWidth, newHeight))
    {
        Detach();

        m_width = newWidth;
        m_height = newHeight;

        gDX11.RecreateSwapChain(newWidth, newHeight);

        Attach();
    }

    gDX11.BeginFrame();
}

void Device::BeginView()
{
    gDX11.BeginView();

    //m_frameViewVars = customViewVars ? customViewVars : &m_defaultViewVars;

    /* cheeky fixup as data is non-const (we could copy data instead)
    if (customViewVars)
    {
        if (customViewVars->m_depthStencilTexture == NULL)
            customViewVars->m_depthStencilTexture = m_defaultViewVars.m_depthStencilTexture;
        if (customViewVars->m_deferredLighting == NULL)
            customViewVars->m_deferredLighting = m_defaultViewVars.m_deferredLighting;
    }
    else
    {
#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
        m_defaultViewVars.m_renderTargetTexture = m_effectStack->GetHead(this);
#endif
    }
*/

    //ClearCurrentDepthStencil(); << don't do this, we don't want to access anything, we haven't set targets and ViewVars is largely legacy now

    // should these be in BeginFrame?
    for (DeviceInitable* initable : m_initables)
        initable->BeginView(this);
}

void Device::SetCamera(Camera* camera)
{
    m_activeCamera = camera;

    for (DeviceInitable* initable : m_initables)
        initable->SetCamera(camera);

    gDX11.SetCamera(camera);
}

void Device::ClearRenderTarget(Texture* texture, float* clearColour4)
{
    assert(texture->GetType() == Texture::RenderTarget);

    if (clearColour4 == NULL)
        clearColour4 = s_clearColour;

    DX11RenderTargetTexture* dxTexture = (DX11RenderTargetTexture*)texture;

#ifdef USE_SRGB
    float srgbClearColour4[4];
    bool srgbise = dxTexture->m_dxgiFormat == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    if (srgbise)
    {
        srgbClearColour4[0] = /*SRGBiseChannel*/(clearColour4[0]);
        srgbClearColour4[1] = /*SRGBiseChannel*/(clearColour4[1]);
        srgbClearColour4[2] = /*SRGBiseChannel*/(clearColour4[2]);
        srgbClearColour4[3] = clearColour4[3];
        clearColour4 = srgbClearColour4;
    }
#endif

    for (uint32_t a = 0; a < dxTexture->GetNumLayers(); ++a)
    {
        for (uint32_t m = 0; m < dxTexture->GetNumMips(); ++m)
        {
            TextureViewData data;
            data.m_mipIndex = m;
            data.m_layerIndex = a;
            
            ID3D11RenderTargetView* rtv = dxTexture->GetRTV(data);

            gDX11.m_immediateContext->ClearRenderTargetView(rtv, clearColour4);
        }
    }
}

void Device::SetVertexBuffer(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceVertexBuffer = (DX11VertexBuffer*)vertexBuffer;

    // https://msdn.microsoft.com/en-us/library/windows/desktop/bb205117(v=vs.85).aspx#Create_Input_Buffers
    UINT stride = deviceVertexBuffer->m_stride;
    UINT offset = 0;

    ID3D11Buffer* dxBuffer = deviceVertexBuffer->m_d3dBuffer;
    gDX11.m_immediateContext->IASetVertexBuffers(
        0,              // the first input slot for binding
        1,              // the number of buffers in the array
        &dxBuffer,      // the array of vertex buffers
        &stride,        // array of stride values, one for each buffer
        &offset);       // array of offset values, one for each buffer

    // Set the input layout
    gDX11.m_immediateContext->IASetInputLayout(deviceVertexBuffer->m_vertexLayout);
}

void Device::SetIndexBuffer(IndexBuffer* indexBuffer)
{
    DX11IndexBuffer* deviceIndexBuffer = (DX11IndexBuffer*)indexBuffer;

    gDX11.m_immediateContext->IASetIndexBuffer(deviceIndexBuffer->m_d3dBuffer, DXGI_FORMAT_R32_UINT, 0);
}

void Device::GetViewportRect(struct ScissorRect& viewportRect) const
{
    viewportRect.left = gDX11.m_viewportRect.left;
    viewportRect.top = gDX11.m_viewportRect.top;
    viewportRect.right = gDX11.m_viewportRect.right;
    viewportRect.bottom = gDX11.m_viewportRect.bottom;
}

void Device::SetScissorRect(ScissorRect& scissorRect)
{
    D3D11_RECT finalScissorRect;
    finalScissorRect.left = scissorRect.left;
    finalScissorRect.top = scissorRect.top;
    finalScissorRect.right = scissorRect.right;
    finalScissorRect.bottom = scissorRect.bottom;

    gDX11.m_immediateContext->RSSetScissorRects(1, &finalScissorRect);
}

void Device::SetLightingPixelConstantBuffer(const LightingPixelConstantBuffer& cbData)
{
    gDX11.SetLightingPixelConstantBuffer(cbData);
}

void Device::SetLastUseOfRenderTargetInFrame(Texture* texture)
{
    // dx doesn't require texture layouts
}

void Device::SetObjectRenderData(const ObjectRenderData& renderData)
{
    m_worldMatrix = renderData.m_worldMatrix;

    gDX11.SetObjectRenderData(renderData, m_worldMatrix, m_activeCamera);
}

void Device::SetGlobalBuffer(const GlobalBufferType bufferType, StructuredBuffer* structuredBuffer)
{
    gDX11.SetGlobalBuffer(bufferType, structuredBuffer);
}

void Device::SetMaterial(Material* material)
{
    DX11Material* deviceMaterial = (DX11Material*)material;
    assert(deviceMaterial);

    deviceMaterial->Set(this);
}

void Device::WriteMarker(const char* text)
{
    gDX11.WriteNextTimestamp(text);
}

void Device::PopulatePassTimings(PassTimingVector& passTimings) const
{
    passTimings = gDX11.GetPassTimings();
}

void Device::PushDebugEvent(const char* text)
{
    if (gDX11.m_annotation)
    {
        const size_t bufferCount = 256;
        wchar_t buffer[bufferCount];
        size_t numConverted;
        mbstowcs_s(&numConverted, buffer, text, bufferCount);

        gDX11.m_annotation->BeginEvent(buffer);
    }

    #ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
    m_debugMarkers.push_back(text);
    #endif
}

void Device::PopDebugEvent()
{
    if (gDX11.m_annotation)
        gDX11.m_annotation->EndEvent();

    #ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
    m_debugMarkers.pop_back();
    #endif
}

void Device::Draw(UINT vertexCount, UINT startVertexLocation)
{
    gDX11.m_immediateContext->Draw(vertexCount, startVertexLocation);
}

void Device::DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation)
{
    gDX11.m_immediateContext->DrawIndexed(vertexCount, startIndexLocation, baseVertexLocation);
}

// note: immediate flag is ignored
void Device::CopyTexture(Texture* src, Texture* dst, const bool immediate)
{
    DX11Texture* dxDst = (DX11Texture*)dst;
    DX11Texture* dxSrc = (DX11Texture*)src;

    // likely many more combinations are possible, keeping assert safe for now
    // eg. i think RenderTarget -> StagingRead has worked before
    assert(
        (src->GetType() == Texture::StagingWrite && dst->GetType() == Texture::RenderTarget) ||
        (src->GetType() == Texture::Texture2D    && dst->GetType() == Texture::StagingRead));

    gDX11.m_immediateContext->CopyResource(dxDst->m_resource, dxSrc->m_resource);
}

void Device::EndView()
{
}

void Device::Present(bool isQuitting)
{
    gDX11.PrePresent();

#ifdef DEBUG_DISABLE_FPS_CAP
    gDX11.m_swapChain->Present(0, 0);
#else
    gDX11.m_swapChain->Present(1, 0);
#endif

    gDX11.PostPresent();
}

size_t Device::GetSwapChainLength() const
{
    return 1U;
}
