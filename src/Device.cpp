// TOOO: should break context stuff out into own class, per d3d abstraction?

#include "stdafx.h"
#include "Device.h"
#include "Camera.h"
#include "DX11/Buffer/DX11VertexBuffer.h"
#include "DX11/Buffer/DX11IndexBuffer.h"
#include "DX11/Buffer/DX11ConstantBuffer.h"
#include "DX11/Texture/DX11Texture.h"
#include "DX11/Texture/DX11RenderTargetTexture.h"
#include "DX11/Texture/DX11DepthStencilTexture.h"
#include "DX11/Texture/DX11TextureSampler.h"
#include "DX11/DX11ShaderCode.h"
#include "DX11/DX11VertexShader.h"
#include "DX11/DX11PixelShader.h"
#include "DX11/State/DX11BlendState.h"
#include "DX11/State/DX11RasteriserState.h"
#include "DX11/State/DX11DepthStencilState.h"
#include "DX11/DX11Material.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"
#include "State/BlendState.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Line.h"
#include "DebugUtil/Options/DeviceOptions.h"
#include "Resources/Resources.h"

#include "contrib/DirectXTex/src/WICTextureLoader.h" // something portable accross win7 to win10 which also supports jpg
#include "contrib/DirectXTex/src/DirectXTex.h"

#pragma comment(lib, "D3D11.lib")

const bool DeviceDebug_ReportLeaks = 1;

Device* Device::sm_device = NULL;
float g_ambient = 0.2f;

Device::Device(HWND hWnd, const unsigned int width, const unsigned int height)
    :   m_width(width)
    ,   m_height(height)
    ,   m_activeCamera(NULL)
    ,   m_depthStencilTexture(NULL)
    ,   m_annotation(NULL)
{
    assert(!sm_device);
    sm_device = this;

    m_currentRenderTargets.m_numTargets = 0;

    CreateSwapChain(hWnd);
    CreateEventMarkerInterface();
    CreateDefaultDepthBuffer();
    CreateBackBuffer();
    SetDefaultTargets();
    SetupViewport();
    CreateConstantBuffers();
    CreateNullCamera();
    CreateDefaultRasterizerState();
    CreateDefaultBlendState();
    #ifdef DEFERRED_LIGHTING
    CreateDeferredResources();
    #endif

    m_materialManager = new MaterialManager;
    m_textureManager = new TextureManager;
    Resources::Init();

    Locators::Init(this);
    Text::Init(this);
    Line::Init(this);
}

Device::~Device()
{
    Line::Done();
    Text::Done();
    Locators::Done();

    #ifdef DEFERRED_LIGHTING
    DestroyDeferredResources();
    #endif

    Resources::Done();
    delete m_textureManager;
    delete m_materialManager;

    // CreateDefaultBlendState
    assert(m_blendStateStack.size() == 1);
    delete m_defaultBlendState;

    // CreateDefaultRasterizerState
    assert(m_rasteriserStateStack.size() == 1);
    delete m_defaultRasteriserState;

    // CreateNullCamera
    delete m_nullCamera;

    // CreateConstantBuffers
    delete m_perFrameVertexConstantBuffer;
    delete m_perObjectVertexConstantBuffer;
    delete m_perFramePixelConstantBuffer;
    delete m_perObjectPixelConstantBuffer;

    // CreateBackBuffer
    m_backBuffer->Release();

    // CreateDepthBuffer
    m_immediateContext->OMSetDepthStencilState(NULL, 0); // failed attempt to fix intref
    assert(m_depthStencilStateStack.size() == 1);
    delete m_depthStencilState;
    delete m_debugDepthStencilState;
    delete m_depthStencilTexture;

    // CreateEventMarkerInterface
    if (m_annotation)
        m_annotation->Release();

    // CreateSwapChain()
    m_swapChain->Release();

    m_immediateContext->OMSetBlendState(NULL, NULL, 0xffffffff); // failed attempt to fix intref
    m_immediateContext->ClearState();
    m_immediateContext->Flush();
    m_immediateContext->Release();

    #ifdef DEBUG_CREATE_DEBUG_DEVICE
    if (DeviceDebug_ReportLeaks && m_device)
    {
        const UINT D3D11_RLDO_IGNORE_INTERNAL = 4; // cheeky reserved usage. ignores intrefs which i can't figure out how to clear
        ID3D11Debug* debugDev;
        m_device->QueryInterface(__uuidof(ID3D11Debug), reinterpret_cast<void**>(&debugDev));
        debugDev->ReportLiveDeviceObjects(D3D11_RLDO_FLAGS (D3D11_RLDO_DETAIL | D3D11_RLDO_IGNORE_INTERNAL));
        debugDev->Release();
    }
    #endif

    m_device->Release();

    assert(sm_device);
    sm_device = NULL;
}

void Device::CreateSwapChain(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 1;
    sd.BufferDesc.Width = m_width;
    sd.BufferDesc.Height = m_height;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    // scd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;     // allow full-screen switching http://www.directxtutorial.com/Lesson.aspx?lessonid=11-4-4

    D3D_FEATURE_LEVEL featureLevels = D3D_FEATURE_LEVEL_11_0;

    HRESULT hr = S_OK;
    D3D_FEATURE_LEVEL featureLevel;

    UINT flags = 0;
#ifdef DEBUG_CREATE_DEBUG_DEVICE
    flags = D3D11_CREATE_DEVICE_DEBUG/* | D3D11_CREATE_DEVICE_DEBUGGABLE*/;
#endif

    if (FAILED(hr = D3D11CreateDeviceAndSwapChain(
        NULL, // default adapter
        D3D_DRIVER_TYPE_HARDWARE,
        NULL,
        flags,
        &featureLevels,
        1,
        D3D11_SDK_VERSION,
        &sd,
        &m_swapChain,
        &m_device,
        &featureLevel,
        &m_immediateContext)))
    {
        assert(false);
    }
}

void Device::CreateEventMarkerInterface()
{
    HRESULT hr = m_immediateContext->QueryInterface(__uuidof(ID3DUserDefinedAnnotation), reinterpret_cast<void**>(&m_annotation));
    if (!SUCCEEDED(hr))
        Log("failed to create ID3DUserDefinedAnnotation"); // apparently fails pre-win7
}

// https://msdn.microsoft.com/en-gb/library/windows/desktop/bb205074(v=vs.85).aspx
// refer to this when we want to read from depth buffer (affects Format and BindFlags)
void Device::CreateDefaultDepthBuffer()
{
    m_depthStencilTexture = (DX11DepthStencilTexture*)CreateDepthBuffer(ResourceName("DefaultDepthBuffer"), m_width, m_height);

    // create the state
    DepthStencilStateSetup dsSetup;
    m_depthStencilState = CreateDepthStencilState(ResourceName("DefaultDSS"), dsSetup);

    // Bind depth stencil state
    PushDepthStencilState(m_depthStencilState);

    // create the debug depth stencil state
    dsSetup.m_depthTest = false;
    m_debugDepthStencilState = CreateDepthStencilState(ResourceName("DebugDSS"), dsSetup);
}

void Device::CreateBackBuffer()
{
    // http://www.directxtutorial.com/Lesson.aspx?lessonid=11-4-3
    // set output

    // get the address of the back buffer
    ID3D11Texture2D *backBuffer;
    m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&backBuffer);

    // use the back buffer address to create the render target
    m_device->CreateRenderTargetView(backBuffer, NULL, &m_backBuffer);
    backBuffer->Release();
}

void Device::SetDefaultTargets()
{
    // set the render target as the back buffer
    assert(m_depthStencilTexture);
    InternalSetRenderTargets(1, &m_backBuffer, m_depthStencilTexture->m_depthStencilView);
}

void Device::SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil)
{
    static const int MaxRenderTargets = 4;
    ID3D11RenderTargetView* rtView[MaxRenderTargets];
    assert(numRenderTargets <= MaxRenderTargets);

    for (unsigned int i = 0; i < numRenderTargets; ++i)
    {
        assert(renderTargets[i]->GetType() == Texture::RenderTarget);
        DX11RenderTargetTexture* deviceTarget = (DX11RenderTargetTexture*)renderTargets[i];

        assert(deviceTarget);
        rtView[i] = deviceTarget->m_renderTargetView;
    }

    assert(depthStencil);
    assert(depthStencil->GetType() == Texture::DepthBuffer);
    DX11DepthStencilTexture* deviceDepthStencil = (DX11DepthStencilTexture*)depthStencil;

    InternalSetRenderTargets(numRenderTargets, &rtView[0], deviceDepthStencil->m_depthStencilView);
}

void Device::InternalSetRenderTargets(UINT numViews, ID3D11RenderTargetView *const *ppRenderTargetViews, ID3D11DepthStencilView *pDepthStencilView)
{
    m_currentRenderTargets.m_numTargets = numViews;
    memcpy(m_currentRenderTargets.m_rtView, ppRenderTargetViews, sizeof(ID3D11RenderTargetView*) * numViews);
    m_currentRenderTargets.m_depthStencilView = pDepthStencilView;

    m_immediateContext->OMSetRenderTargets(numViews, ppRenderTargetViews, pDepthStencilView); // only this should directly call OMSetRenderTargets() or Clear() won't work
}

void Device::SetupViewport()
{
    // Set the viewport
    D3D11_VIEWPORT viewport;
    ZeroMemory(&viewport, sizeof(D3D11_VIEWPORT));

    viewport.TopLeftX = 0;
    viewport.TopLeftY = 0;
    viewport.Width = (FLOAT)m_width;
    viewport.Height = (FLOAT)m_height;
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;

    m_immediateContext->RSSetViewports(1, &viewport);
}

void Device::CreateConstantBuffers()
{
    m_perFrameVertexConstantBuffer = CreateConstantBuffer(std::string("devicePerFrameVCB"), NULL, sizeof(PerFrameVertexConstantBuffer), true);
    m_perObjectVertexConstantBuffer = CreateConstantBuffer(std::string("devicePerObjectVCB"), NULL, sizeof(PerObjectVertexConstantBuffer), true);

    m_perFramePixelConstantBuffer = CreateConstantBuffer(std::string("devicePerFramePCB"), NULL, sizeof(PerFramePixelConstantBuffer), true);
    m_perObjectPixelConstantBuffer = CreateConstantBuffer(std::string("devicePerObjectPCB"), NULL, sizeof(PerObjectPixelConstantBuffer), true);
}

void Device::CreateNullCamera()
{
    Camera::PerspectiveVars nullPerspectiveVars;
    nullPerspectiveVars.m_aspect = GetAspect();
    m_nullCamera = new Camera;
    m_nullCamera->SetPerspectiveVars(nullPerspectiveVars);
}

void Device::CreateDefaultRasterizerState()
{
    RasteriserStateSetup setup;
    setup.m_cullMode = CullMode_Back;

    m_defaultRasteriserState = CreateRasteriserState(ResourceName("defaultRS"), setup);
    PushRasteriserState(m_defaultRasteriserState);
}

void Device::CreateDefaultBlendState()
{
    BlendStateSetup defaultBlendState;
    m_defaultBlendState = CreateBlendState(ResourceName("defaultBS"), defaultBlendState);
    PushBlendState(m_defaultBlendState);
}

Texture* Device::CreateTexture(const std::string& filename, const bool isCubeMap)
{
    if (isCubeMap)
    {
        const unsigned int numFaces = 6;

        const char* axisNames[] = // order from https://msdn.microsoft.com/en-us/library/windows/desktop/ff476906(v=vs.85).aspx
        {
            "posx",
            "negx",
            "posy",
            "negy",
            "posz",
            "negz",
        };
        assert(sizeof(axisNames) / sizeof(axisNames[0]) == numFaces);

        const char* ext = strrchr(filename.c_str(), '.');
        assert(ext);

        std::string baseName(filename);
        baseName.resize(ext - filename.c_str());

        ID3D11ShaderResourceView* view[numFaces];
        D3D11_TEXTURE2D_DESC firstFaceDesc;

        for (unsigned int i = 0; i < numFaces; ++i)
        {
            std::string sideName(baseName);
            sideName.append("-");
            sideName.append(axisNames[i]);
            sideName.append(ext);

            std::wstring wName;
            wName.assign(sideName.begin(), sideName.end());

            view[i] = LoadTexture(wName.c_str());
            assert(view[i]);

            if (i == 0)
            {
                PopulateDesc(view[i], firstFaceDesc);
            }
            else
            {
                D3D11_TEXTURE2D_DESC desc;
                PopulateDesc(view[i], desc);
                assert(desc.Width == firstFaceDesc.Width);
                assert(desc.Height == firstFaceDesc.Height);
            }
        }

        D3D11_TEXTURE2D_DESC desc;
        desc.Width = firstFaceDesc.Width;
        desc.Height = firstFaceDesc.Height;
        desc.MipLevels = firstFaceDesc.MipLevels;
        desc.ArraySize = numFaces;
        desc.Format = firstFaceDesc.Format;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;

        ID3D11Texture2D* dxDstTexture;
        HRESULT hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
        assert(SUCCEEDED(hr));

        SetDebugObjectName(dxDstTexture, filename);

        for(unsigned int i = 0; i < numFaces; ++i)
        {
            ID3D11Resource* dxSrcResource = NULL;
            view[i]->GetResource(&dxSrcResource);
            assert(dxSrcResource);

            m_immediateContext->CopySubresourceRegion(
                dxDstTexture,
                i,
                0, 0, 0,
                dxSrcResource,
                0,
                NULL);

            dxSrcResource->Release();

            view[i]->Release();
        }

        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
        viewDesc.Format = desc.Format;
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
        viewDesc.TextureCube.MipLevels = desc.MipLevels;
        viewDesc.TextureCube.MostDetailedMip = 0;

        ID3D11ShaderResourceView* dxView = NULL;
        hr = m_device->CreateShaderResourceView(dxDstTexture, &viewDesc, &dxView);
        assert(SUCCEEDED(hr));

        DX11Texture* deviceTexture = DX11Texture::Create(m_device, filename, dxView, desc.Width, desc.Height, Texture::CubeMap);

        dxDstTexture->Release();

        return deviceTexture;
    }
    else
    {
        std::wstring wName;
        wName.assign(filename.begin(), filename.end()); // thanks http://blog.mijalko.com/2008/06/convert-stdstring-to-stdwstring.html
        ID3D11ShaderResourceView* view = LoadTexture(wName.c_str());

        if (view)
        {
            D3D11_TEXTURE2D_DESC desc;
            PopulateDesc(view, desc);
            return DX11Texture::Create(m_device, filename, view, desc.Width, desc.Height, Texture::Texture2D);
        }

        return NULL;
    }
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    // Texture
    D3D11_TEXTURE2D_DESC desc;
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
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
    srViewDesc.Format = desc.Format;
    srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srViewDesc.TextureCube.MipLevels = desc.MipLevels;
    srViewDesc.TextureCube.MostDetailedMip = 0;

    ID3D11ShaderResourceView* dxShaderResourceView = NULL;
    hr = m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
    assert(SUCCEEDED(hr));

    // RTV
    D3D11_RENDER_TARGET_VIEW_DESC rtViewDesc;
    rtViewDesc.Format = desc.Format;
    rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    rtViewDesc.Texture2D.MipSlice = 0;

    ID3D11RenderTargetView* dxRenderTargetView = NULL;
    hr = m_device->CreateRenderTargetView(dxDstTexture, &rtViewDesc, &dxRenderTargetView);
    assert(SUCCEEDED(hr));

    // 
    DX11RenderTargetTexture* deviceTexture = DX11RenderTargetTexture::Create(m_device, "RenderTarget", dxShaderResourceView, dxRenderTargetView, desc.Width, desc.Height, Texture::RenderTarget);
    dxDstTexture->Release();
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

    // 
    DX11DepthStencilTexture* deviceTexture = DX11DepthStencilTexture::Create(m_device, "DepthStencil", dxShaderResourceView, dxDepthStencilView, desc.Width, desc.Height, Texture::DepthBuffer);
    dxDstTexture->Release();
    return deviceTexture;
}

Material* Device::CreateMaterial(const MaterialSetup& setup)
{
    return new DX11Material(setup);
}

ID3D11ShaderResourceView* Device::LoadTexture(LPCTSTR srcFile)
{
    ID3D11ShaderResourceView* view;

    // most samples i have seem to try to load from full paths, generally the textures are in the same dir
    LPCTSTR lastSlash = wcsrchr(srcFile, L'/');
    if (lastSlash)
        srcFile = lastSlash + 1;

    // we could use D3DX11CreateShaderResourceViewFromFile(), but D3DX isn't in Windows8+
    // see https://msdn.microsoft.com/en-us/library/windows/desktop/ff476283(v=vs.85).aspx
    // which advises DirectXTK or DirectXText (the latter loads jpg)

    const wchar_t* tail = srcFile + wcslen(srcFile);
    if (wcslen(srcFile) > 4 && !wcscmp(tail - 4, L".tga"))
    {
        DirectX::ScratchImage scratch;
        DirectX::TexMetadata meta;
        HRESULT hr = DirectX::LoadFromTGAFile(srcFile, &meta, scratch);
        assert(SUCCEEDED(hr));

        D3D11_TEXTURE2D_DESC desc;
        desc.Width = (UINT)meta.width;
        desc.Height = (UINT)meta.height;
        desc.MipLevels = (UINT)meta.mipLevels;
        desc.ArraySize = (UINT)meta.arraySize;
        desc.Format = meta.format;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = 0;

        const int bpp = 32; // TODO: this shouldn't be hardcoded
        size_t rowPitch = (meta.width * bpp + 7) / 8;
        size_t imageSize = rowPitch * meta.height;

        D3D11_SUBRESOURCE_DATA sub;
        sub.pSysMem = scratch.GetPixels(); // not sure if this will work for mips
        sub.SysMemPitch = (UINT)rowPitch;
        sub.SysMemSlicePitch = (UINT)imageSize;

        ID3D11Texture2D* dxTexture;
        hr = m_device->CreateTexture2D(&desc, &sub, &dxTexture);
        assert(SUCCEEDED(hr));

        SetDebugObjectName(dxTexture, srcFile);

        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
        viewDesc.Format = meta.format;
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        viewDesc.Texture2D.MipLevels = (UINT)meta.mipLevels;
        viewDesc.Texture2D.MostDetailedMip = 0;

        hr = m_device->CreateShaderResourceView(dxTexture, &viewDesc, &view);
        assert(SUCCEEDED(hr));

        dxTexture->Release(); // View will keep a ref to the texture
    }
    else
    {
        ID3D11Resource* texture;

        HRESULT hr = DirectX::CreateWICTextureFromFile(
            m_device,
            srcFile,
            &texture,
            &view);
        assert(SUCCEEDED(hr));

        SetDebugObjectName(texture, srcFile);

        texture->Release(); // View will keep a ref to the texture
    }

    SetDebugObjectName(view, srcFile);

    return view;
}

void Device::PopulateDesc(ID3D11ShaderResourceView* view, D3D11_TEXTURE2D_DESC& desc)
{
    ID3D11Resource* resource = NULL;
    view->GetResource(&resource);
    assert(resource);

    ID3D11Texture2D* texture2D = NULL;
    resource->QueryInterface<ID3D11Texture2D>(&texture2D);
    assert(texture2D);

    texture2D->GetDesc(&desc);

    texture2D->Release();
    resource->Release();
}

TextureSampler* Device::CreateTextureSampler(const class TextureSamplerSetup& samplerSetup)
{
    return DX11TextureSampler::Create(m_device, samplerSetup);
}

BlendState* Device::CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup)
{
    return DX11BlendState::Create(m_device, debugName, setup);
}

RasteriserState* Device::CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup)
{
    return DX11RasteriserState::Create(m_device, debugName, setup);
}

DepthStencilState* Device::CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup)
{
    return DX11DepthStencilState::Create(m_device, debugName, setup);
}

// semantics: https://msdn.microsoft.com/en-us/library/windows/desktop/bb509647(v=vs.85).aspx
VertexLayout* Device::CreateLayout(const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
{
    return DX11VertexLayout::Create(m_device, setup, vertexShaderCode);
}

VertexBuffer* Device::CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, class VertexLayout* layout, const bool isDynamic)
{
    return DX11VertexBuffer::Create(m_device, debugName, data, num, layout, isDynamic);
}

IndexBuffer* Device::CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num)
{
    return DX11IndexBuffer::Create(m_device, debugName, data, num);
}

ConstantBuffer* Device::CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic)
{
    return DX11ConstantBuffer::Create(m_device, debugName, data, num, isDynamic);
}

ShaderCode* Device::Compile(const ShaderCodeSetup& setup, bool assertOnError)
{
    return DX11ShaderCode::Create(m_device, setup, assertOnError);
}

VertexShader* Device::CreateVertexShader(ShaderCode* shaderCode, bool assertOnError)
{
    return DX11VertexShader::Create(m_device, shaderCode, assertOnError);
}

PixelShader* Device::CreatePixelShader(ShaderCode* shaderCode, bool assertOnError)
{
    return DX11PixelShader::Create(m_device, shaderCode, assertOnError);
}

void Device::RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef)
{
    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    DX11VertexShader* deviceVertexShader = (DX11VertexShader*)*vertexShaderRef;
    DX11PixelShader* devicePixelShader = (DX11PixelShader*)*pixelShaderRef;

    VertexShader* vertexShader = NULL;
    PixelShader* pixelShader = NULL;

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(deviceVertexShader->m_shaderCodeSetup, false));
    if (vertexShaderCode.get())
        vertexShader = CreateVertexShader(vertexShaderCode.get(), false);

    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(devicePixelShader->m_shaderCodeSetup, false));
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
    #endif
}

void* Device::Map(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
    return MapGenericBuffer(deviceBuffer);
}

void Device::Unmap(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
    UnmapGenericBuffer(deviceBuffer);
}

void* Device::Map(ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    return MapGenericBuffer(deviceBuffer);
}

void Device::Unmap(ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    UnmapGenericBuffer(deviceBuffer);
}

void* Device::MapGenericBuffer(DX11Buffer* buffer)
{
    D3D11_MAPPED_SUBRESOURCE resource;
    HRESULT hr = m_immediateContext->Map(buffer->m_d3dBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &resource);
    assert(SUCCEEDED(hr));

    return resource.pData;
}

void Device::UnmapGenericBuffer(DX11Buffer* buffer)
{
    m_immediateContext->Unmap(buffer->m_d3dBuffer, 0);
}

void Device::BeginFrame()
{
#ifdef DEFERRED_LIGHTING
    PushDebugEvent("Deferred render");
    SetMainPassDeferredTargets();
#endif

    Line::BeginFrame();
    Locators::BeginFrame();
    Text::BeginFrame();
}

void Device::Clear() // TODO: note this clears the CURRENT target AND depth
{
    for (unsigned int i = 0; i < m_currentRenderTargets.m_numTargets; ++i)
    {
        // 1 is particularly for diffuse so we can have a clear colour
        // but we also need it for spec.a otherwise the pow() makes -INF and we get NANs
        float clearColour[4] = { 0,0,0,1 }; 

        if (i == 0) // diffuse (TODO: add enum. tbh clearing should be explicit, this code is called in many places)
        {
            clearColour[1] = 0.2f;
            clearColour[2] = 0.4f; 

            #ifdef DEFERRED_LIGHTING
            // hack: in DEFERRED_LIGHTING this will get multiplied by g_fAmbient (currently 0.2) so gets darker 
            // TODO: fixme this is silly (ambient should be its own pass anyway)
            clearColour[1] /= g_ambient;
            clearColour[2] /= g_ambient;
            #endif
        }

        m_immediateContext->ClearRenderTargetView(m_currentRenderTargets.m_rtView[i], clearColour); // D3DXCOLOR(rgba) should work?
    }

    if (m_currentRenderTargets.m_depthStencilView) // hack?
        m_immediateContext->ClearDepthStencilView(m_currentRenderTargets.m_depthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

    //Locators::Render(DirectX::XMMatrixIdentity());
    //Text::Render3D("Hello, world", DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 0)));
}

void Device::SetVertexShader(VertexShader* shader)
{
    DX11VertexShader* deviceVertexShader = (DX11VertexShader*)shader;
    m_immediateContext->VSSetShader(deviceVertexShader->m_vertexShader, NULL, 0);
}

void Device::SetPixelShader(PixelShader* shader)
{
    DX11PixelShader* devicePixelShader = (DX11PixelShader*)shader;
    m_immediateContext->PSSetShader(devicePixelShader->m_pixelShader, NULL, 0);
}

void Device::SetVertexBuffer(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceVertexBuffer = (DX11VertexBuffer*)vertexBuffer;

    // https://msdn.microsoft.com/en-us/library/windows/desktop/bb205117(v=vs.85).aspx#Create_Input_Buffers
    UINT stride = deviceVertexBuffer->m_stride;
    UINT offset = 0;

    ID3D11Buffer* dxBuffer = deviceVertexBuffer->m_d3dBuffer;
    m_immediateContext->IASetVertexBuffers(
        0,              // the first input slot for binding
        1,              // the number of buffers in the array
        &dxBuffer,      // the array of vertex buffers
        &stride,        // array of stride values, one for each buffer
        &offset);       // array of offset values, one for each buffer

    // Set the input layout
    m_immediateContext->IASetInputLayout(deviceVertexBuffer->m_vertexLayout);
}

void Device::SetIndexBuffer(IndexBuffer* indexBuffer)
{
    DX11IndexBuffer* deviceIndexBuffer = (DX11IndexBuffer*)indexBuffer;

    m_immediateContext->IASetIndexBuffer(deviceIndexBuffer->m_d3dBuffer, DXGI_FORMAT_R32_UINT, 0);
}

void Device::SetVertexConstantBuffer(ConstantBuffer* constantBuffer, const UINT slot)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->VSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void Device::SetPixelConstantBuffer(ConstantBuffer* constantBuffer, const UINT slot)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->PSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void Device::SetTopology(Topology topology)
{
    D3D_PRIMITIVE_TOPOLOGY dxTopology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    switch(topology)
    {
    case Topology_Points:   dxTopology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;      break;
    case Topology_TriList:  dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;   break;
    case Topology_TriStrip: dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;  break;
    case Topology_LineList: dxTopology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;       break;
    default:                assert(0);                                          break;
    }
    m_immediateContext->IASetPrimitiveTopology(dxTopology);
}

void Device::SetCamera(Camera* camera)
{
    m_activeCamera = camera;

    Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetPerspectiveMatrix());
}

void Device::SetPerFrameConstants()
{
    Camera* camera = GetCamera();

    ConstantBufferMapHelper<PerFrameVertexConstantBuffer> vertex(m_immediateContext, m_perFrameVertexConstantBuffer);
    {
        PerFrameVertexConstantBuffer* cb = vertex.Map();
        vertex.Unmap();
    }
    vertex.SetVertex(VertexConstantBufferID_PerFrame);

    DirectX::XMVECTOR lightVector = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1, 1.0f, 0));
    //DirectX::XMVECTOR origLightVector = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1.0f, 1));

    ConstantBufferMapHelper<PerFramePixelConstantBuffer> pixel(m_immediateContext, m_perFramePixelConstantBuffer);
    {
        PerFramePixelConstantBuffer* cb = pixel.Map();

        cb->m_eyeWorldPos = camera->GetEyePos();

        lightVector = DirectX::XMVector3Normalize(lightVector);

        DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix());
        viewMatrix.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

#ifndef TANGENT_SPACE_LIGHTING
        if (GetAsyncKeyState(VK_SHIFT) != 0)
            lightVector = DirectX::XMVector3Transform(lightVector, viewMatrix); // without this, we are rotating the camera, but the light stats still
#endif
        DirectX::XMStoreFloat3(&cb->m_lightDir, lightVector);

        cb->m_ambient = g_ambient;

        pixel.Unmap();
    }
    pixel.SetPixel(VertexConstantBufferID_PerFrame);

    #ifdef DEFERRED_LIGHTING // copy values to deferred CB now, while we have the transformed light vector available
    SetDeferredConstants(lightVector, camera);
    #endif

    // debug: render the light's position
    Locators::Queue(DirectX::XMMatrixTranslationFromVector(DirectX::XMVectorScale(lightVector, 5.0f)));
//    Locators::Render(DirectX::XMMatrixTranslation(0, 5, 0));
}

void Device::SetPerObjectConstants(const DirectX::XMMATRIX& objectWorldMatrix)
{
    m_worldMatrix = objectWorldMatrix;

    Camera* camera = GetCamera();

    ConstantBufferMapHelper<PerObjectVertexConstantBuffer> vertex(m_immediateContext, m_perObjectVertexConstantBuffer);
    {
        PerObjectVertexConstantBuffer* cb = vertex.Map();
        cb->m_world = 
            XMMatrixTranspose(m_worldMatrix);
        cb->m_worldView =
            XMMatrixTranspose(
                m_worldMatrix *
                camera->GetViewMatrix());
        /*cb->m_worldViewProjection = DirectX::XMMatrixMultiply(m_worldMatrix,camera->GetViewMatrix());
        cb->m_worldViewProjection = DirectX::XMMatrixMultiply(cb->m_worldViewProjection, camera->GetPerspectiveMatrix());
        cb->m_worldViewProjection = XMMatrixTranspose(cb->m_worldViewProjection);*/
        cb->m_worldViewProjection =
            XMMatrixTranspose(
                m_worldMatrix *
                camera->GetViewMatrix() *
                camera->GetPerspectiveMatrix());

        vertex.Unmap();
    }
    vertex.SetVertex(VertexConstantBufferID_PerObjectGeneric);

    ConstantBufferMapHelper<PerObjectPixelConstantBuffer> pixel(m_immediateContext, m_perObjectPixelConstantBuffer);
    {
        PerObjectPixelConstantBuffer* cb = pixel.Map();
        pixel.Unmap();
    }
    pixel.SetPixel(VertexConstantBufferID_PerObjectGeneric);
}

void Device::SetMaterial(Material* material)
{
    assert(material);

    DX11Material* deviceMaterial = (DX11Material*)material;
    deviceMaterial->Set(m_immediateContext);
}

void Device::PushBlendState(BlendState* state)
{
    DX11BlendState* deviceState = (DX11BlendState*)state;

    m_blendStateStack.push_back(state);
    m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);
}

void Device::PopBlendState()
{
    m_blendStateStack.pop_back();

    assert(m_blendStateStack.size());
    BlendState* state = m_blendStateStack.back();
    DX11BlendState* deviceState = (DX11BlendState*)state;

    m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);
}

void Device::PushRasteriserState(RasteriserState* state)
{
    DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

    m_rasteriserStateStack.push_back(state);
    m_immediateContext->RSSetState(deviceState->m_state);
}

void Device::PopRasteriserState()
{
    m_rasteriserStateStack.pop_back();

    assert(m_rasteriserStateStack.size());
    RasteriserState* state = m_rasteriserStateStack.back();
    DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

    m_immediateContext->RSSetState(deviceState->m_state);
}

void Device::PushDepthStencilState(DepthStencilState* state)
{
    DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state;

    m_depthStencilStateStack.push_back(state);
    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, 1); // nb. not currently StencilRef (1)
}

void Device::PopDepthStencilState()
{
    m_depthStencilStateStack.pop_back();

    assert(m_depthStencilStateStack.size());
    DepthStencilState* state = m_depthStencilStateStack.back();
    DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state;

    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, 1);
}

void Device::PushDebugEvent(const char* text)
{
    if (m_annotation)
    {
        const size_t bufferCount = 256;
        wchar_t buffer[bufferCount];
        size_t numConverted;
        mbstowcs_s(&numConverted, buffer, text, bufferCount);

        m_annotation->BeginEvent(buffer);
    }
}

void Device::PopDebugEvent()
{
    if (m_annotation)
        m_annotation->EndEvent();
}

#ifdef DEFERRED_LIGHTING
void Device::CreateDeferredResources()
{
    m_deferred.m_targetDiffuse =  (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredDiffuse"),  m_width, m_height);
    m_deferred.m_targetSpecular = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredSpecular"), m_width, m_height);
    m_deferred.m_targetNormal =   (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredNormal"),   m_width, m_height);
    m_deferred.m_targetPosition1 = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredPos1"), m_width, m_height);
    m_deferred.m_targetPosition2 = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredPos2"), m_width, m_height);

    m_deferred.m_lightingPixelConstantBuffer  = CreateConstantBuffer(std::string("lightingPCB"), NULL, sizeof(LightingPixelConstantBuffer), true);
    m_deferred.m_lightingVertexConstantBuffer = CreateConstantBuffer(std::string("lightingVCB"), NULL, sizeof(LightingVertexConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    m_deferred.m_textureSampler = DX11TextureSampler::Create(m_device, samplerSetup);

    // create shaders & vertex buffer
    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "DeferredLightingVertex.hlsl", true);
    ShaderCodeSetup pixelSetup (ShaderType_Pixel,  "DeferredLightingPixel.hlsl", true);

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
    //layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(CreateLayout(layoutSetup, vertexShaderCode.get()));

    assert(layout->GetStructSize() == sizeof(LightingVertex)); // nb. we'll fill in the data later

    m_deferred.m_lightingVertexShader = CreateVertexShader(vertexShaderCode.get());
    m_deferred.m_lightingPixelShader = CreatePixelShader(pixelShaderCode.get());

    m_deferred.m_lightingVertexBuffer = CreateVertexBuffer(ResourceName("LightingVB"), NULL, (UINT)layout->GetStructSize(), LightingVertex::Num, layout.get(), true);
}

void Device::DestroyDeferredResources()
{
    delete m_deferred.m_lightingVertexBuffer;
    delete m_deferred.m_lightingVertexShader;
    delete m_deferred.m_lightingPixelShader;

    delete m_deferred.m_textureSampler;

    delete m_deferred.m_lightingPixelConstantBuffer;
    delete m_deferred.m_lightingVertexConstantBuffer;

    delete m_deferred.m_targetDiffuse;
    delete m_deferred.m_targetSpecular;
    delete m_deferred.m_targetNormal;
    delete m_deferred.m_targetPosition1;
    delete m_deferred.m_targetPosition2;
}

void Device::SetDeferredConstants(DirectX::XMVECTOR lightVector, Camera* camera)
{
    m_deferred.m_lightingCamera = camera;

    float zNear, zFar;
    camera->GetZExtents(zNear, zFar);

    ConstantBufferMapHelper<LightingVertexConstantBuffer> vertex(m_immediateContext, m_deferred.m_lightingVertexConstantBuffer);
    {
        LightingVertexConstantBuffer* cb = vertex.Map();

        cb->m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetPerspectiveMatrix()));

        vertex.Unmap();
    }

    ConstantBufferMapHelper<LightingPixelConstantBuffer> pixel(m_immediateContext, m_deferred.m_lightingPixelConstantBuffer);
    {
        LightingPixelConstantBuffer* cb = pixel.Map();

        cb->m_eyeWorldPos = camera->GetEyePos();

        DirectX::XMStoreFloat3(&cb->m_lightDir, lightVector);
        cb->m_ambient = g_ambient;

        // calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
        cb->m_depthPlanes.x = zFar / (zFar - zNear);
        cb->m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

        cb->m_viewZ = zNear;

        cb->m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetPerspectiveMatrix()));
        //cb->m_matInvProjection = DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix() * camera->GetPerspectiveMatrix());

        pixel.Unmap();
    }
}

// TODO: not a very clear function name
void Device::ClearShaderResources()
{
    ID3D11ShaderResourceView* rtv[4] = { NULL, NULL, NULL, NULL };
    m_immediateContext->PSSetShaderResources(0, 4, &rtv[0]);
}

void Device::SetMainPassDeferredTargets()
{
    ClearShaderResources();

    Texture* mrt[4] =
    { 
        m_deferred.m_targetDiffuse, 
        m_deferred.m_targetSpecular, 
        m_deferred.m_targetNormal,
        m_deferred.m_targetPosition1,
    };

    SetRenderTargets(mrt, 4, m_depthStencilTexture);
}

void Device::ApplyLighting()
{
    // set back buffer as target, but with no depth buffer (as we'll be READING from that z buffer)
    //InternalSetRenderTargets(1, &m_backBuffer, NULL);
    ID3D11RenderTargetView* mrt[2] =
    {
        m_backBuffer,
        m_deferred.m_targetPosition2->m_renderTargetView,
    };
    InternalSetRenderTargets(2, mrt, NULL);
    /*BAD:
    m_currentRenderTargets.m_numTargets = 2;
    memcpy(m_currentRenderTargets.m_rtView, mrt, sizeof(ID3D11RenderTargetView*) * 2);
    m_immediateContext->OMSetRenderTargets(2, m_currentRenderTargets.m_rtView, NULL);*/

    // clear the back buffer
    Clear();

    // setup source samplers
    DX11TextureSampler* deviceSampler = (DX11TextureSampler*)m_deferred.m_textureSampler;
    for(unsigned int i = 0; i < 4; i++)
        m_immediateContext->PSSetSamplers((UINT)i, 1, &deviceSampler->m_samplerState);

    // setup source textures (see DeferredLightingPixel.hlsl texture definitions)
    ID3D11ShaderResourceView* rtv[4] =
    {
        m_deferred.m_targetDiffuse->m_shaderResourceView,
        m_deferred.m_targetSpecular->m_shaderResourceView,
        m_deferred.m_targetNormal->m_shaderResourceView,
        m_depthStencilTexture->m_shaderResourceView
    };
    m_immediateContext->PSSetShaderResources(0, 4, &rtv[0]);

    // set constant buffers
    ConstantBufferMapHelper<LightingPixelConstantBuffer> lightVertexCB(m_immediateContext, m_deferred.m_lightingVertexConstantBuffer);
    lightVertexCB.SetVertex(0);

    ConstantBufferMapHelper<LightingPixelConstantBuffer> lightPixelCB(m_immediateContext, m_deferred.m_lightingPixelConstantBuffer);
    lightPixelCB.SetPixel(0);

    //
    Camera* camera = m_deferred.m_lightingCamera;
    float zNear, zFar;
    camera->GetZExtents(zNear, zFar);

    // see m_worldViewProjection in SetPerObjectConstants()
    DirectX::XMMATRIX viewProjectionMatrix =
        /* camera->GetViewMatrix() * */
        camera->GetPerspectiveMatrix();
    DirectX::XMMATRIX invViewProjectionMatrix = DirectX::XMMatrixInverse(NULL, viewProjectionMatrix);

    float nearZ = zNear;
    DirectX::XMVECTOR cameraPos = camera->GetEyePos();
    DirectX::XMMATRIX viewRotation = camera->GetViewMatrix();

    // setup vertex buffer
    LightingVertex* vertexBuffer = (LightingVertex*)Map(m_deferred.m_lightingVertexBuffer);
    vertexBuffer[0].m_position = DirectX::XMFLOAT2(0, 0);
    vertexBuffer[1].m_position = DirectX::XMFLOAT2(0, 1);
    vertexBuffer[2].m_position = DirectX::XMFLOAT2(1, 0);
    vertexBuffer[3].m_position = DirectX::XMFLOAT2(1, 1);

    // http://gamedevs.org/uploads/deferred-shading-tutorial.pdf shows how to use gluUnProject() to generate uvs we'll need
    // http://myweb.lmu.edu/dondi/share/cg/unproject-explained.pdf seems to say unproject merely converts a screen space position to a worldspace one
    // since we don't have a model matrix, and our coordinates are afaik in homogenous space (not in pixel coordinates)
    // i'm assuming we just transform the points by m_invViewProjectionMatrix
/*
    for (unsigned int i = 0; i < 4; ++i)
    {
        // so this is my fairly lame approximation of "Listing 19"
        DirectX::XMFLOAT2& pos2d = vertexBuffer[i].m_position;

        DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(pos2d.x, pos2d.y, nearZ));
        vec = DirectX::XMVector3Transform(vec, invViewProjectionMatrix);
#if 1 // think this is for viewspace
        vec = DirectX::XMVectorSubtract(vec, cameraPos);
        vec = DirectX::XMVector3Normalize(vec);
        vec = DirectX::XMVector3Transform(vec, viewRotation);
#endif

        DirectX::XMStoreFloat2(&vertexBuffer[i].m_view, vec);

        // position in -1 to 1 space
        pos2d.x = (pos2d.x * 2.0f) - 1.0f;
        pos2d.y = (pos2d.y * 2.0f) - 1.0f;
    }
*/
    Unmap(m_deferred.m_lightingVertexBuffer);

    // set shaders and vertex buffer
    SetVertexShader(m_deferred.m_lightingVertexShader);
    SetPixelShader(m_deferred.m_lightingPixelShader);
    SetVertexBuffer(m_deferred.m_lightingVertexBuffer);

    // render fullscreen quad (with uv coordinates calculated from view position)
    SetTopology(Device::Topology_TriStrip);
    Draw(4, 0);
    
    // restore the zbuffer
    ClearShaderResources();
    SetDefaultTargets();

    // restore any constant buffer pointers we've trashed
    ConstantBufferMapHelper<PerFramePixelConstantBuffer> framePixelCB(m_immediateContext, m_perFramePixelConstantBuffer);
    framePixelCB.SetPixel(VertexConstantBufferID_PerFrame);
}
#endif

void Device::Draw(UINT vertexCount, UINT startVertexLocation)
{
    m_immediateContext->Draw(vertexCount, startVertexLocation);
}

void Device::DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation)
{
    m_immediateContext->DrawIndexed(vertexCount, startIndexLocation, baseVertexLocation);
}

void Device::Present()
{
#ifdef DEFERRED_LIGHTING
    PopDebugEvent();
    PushDebugEvent("Deferred lighting");

    // copy from m_deferredDiffuse to back buffer (or correctly: clear back buffer and accumulate lighting to it)
    ApplyLighting();

    PopDebugEvent();
#endif
    
    // render anything which should happen after the deferred render (eg. debug things)
    {
        ScopedDebugEvent overlay(this, "Overlay");

        PushDepthStencilState(m_debugDepthStencilState);

        Line::RenderAll();
        Locators::RenderAll();
        Text::RenderAll();

        PopDepthStencilState();
    }

    m_swapChain->Present(1, 0);
}


ScopedDebugEvent::ScopedDebugEvent(class Device* device, const char* text)
{
#ifdef DEBUG_USE_EVENT_MARKERS
    m_device = device;
    m_device->PushDebugEvent(text);
#endif
}

ScopedDebugEvent::~ScopedDebugEvent()
{
#ifdef DEBUG_USE_EVENT_MARKERS
    m_device->PopDebugEvent();
#endif
}
