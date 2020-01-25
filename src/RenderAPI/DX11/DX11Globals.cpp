// i think ideally we shouldn't include Device.h, Device (and other dx classes) should exclusively call into here

#include "stdafx.h"
#include "RenderAPI/DX11/DX11Globals.h"
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11RenderTargetTexture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11DepthStencilTexture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11TextureSampler.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11ConstantBuffer.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11StructuredBuffer.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "RenderAPI/DeviceOptions.h" // SRGB_PRESENT
#include "System/Log.h"

const bool DeviceDebug_ReportLeaks = 1;

DX11Globals gDX11;

DX11Globals::DX11Globals()
{
    m_mainDepthStencilTexture = NULL;
    m_annotation = NULL;
}

DXGI_FORMAT DX11Globals::SRGBiseFormat(DXGI_FORMAT format)
{
#ifdef USE_SRGB
    switch (format)
    {
    case DXGI_FORMAT_R8G8B8A8_UNORM:
        return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
        break; // already converted to SRGB by something else, ok

    case DXGI_FORMAT_BC1_UNORM:
        return DXGI_FORMAT_BC1_UNORM_SRGB;

    case DXGI_FORMAT_BC3_UNORM:
        return DXGI_FORMAT_BC3_UNORM_SRGB;

    case DXGI_FORMAT_R32G32B32A32_FLOAT:
    case DXGI_FORMAT_R16G16B16A16_FLOAT:
    case DXGI_FORMAT_R32_FLOAT:
    case DXGI_FORMAT_R16_FLOAT:
        break; // floats, don't need to be SRGB as they have plenty of range, ok

    default:
        assert(false); // unhandled
    }
#endif

    return format;
}

void DX11Globals::Init(HWND hWnd, const unsigned int width, const unsigned int height, Device* device)
{
    m_hWnd = hWnd;
    m_width = width;
    m_height = height;
    g_device = device;

    m_currentRenderTargets.m_numTargets = 0;

    CreateDevice();
    CreateSwapChain(hWnd);
    CreateEventMarkerInterface();
    CreateDefaultDepthBuffer();
    CreateBackBuffer();
    SetupViewport();
    SetDefaultScissor();
    CreateConstantBuffers();
    CreateNullTextureAndSampler();
    CreateQueries();
}

void DX11Globals::Done()
{
    DestroyQueries();

    // CreateNullTextureAndSampler
    TextureManager::Free(m_nullTexture);
    delete m_nullSampler;

    // CreateConstantBuffers
    delete m_perViewConstantBuffer;
    delete m_perObjectVertexConstantBuffer;
    delete m_perObjectPixelConstantBuffer;
    delete m_lightingPixelConstantBuffer;
    delete m_boneMatrixConstantBuffer;

    // CreateBackBuffer
    DestroyBackBuffer();

    // CreateDepthBuffer
    DestroyDefaultDepthBuffer();

    // CreateEventMarkerInterface
    if (m_annotation)
        m_annotation->Release();

    // CreateSwapChain()
    DestroySwapChain();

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
        debugDev->ReportLiveDeviceObjects(D3D11_RLDO_FLAGS(D3D11_RLDO_SUMMARY | D3D11_RLDO_DETAIL | D3D11_RLDO_IGNORE_INTERNAL));
        debugDev->Release();
    }
#endif

    m_device->Release();
}

void DX11Globals::CreateDevice()
{
    D3D_FEATURE_LEVEL featureLevels = D3D_FEATURE_LEVEL_11_0;

    HRESULT hr = S_OK;
    D3D_FEATURE_LEVEL featureLevel;

    UINT flags = 0;
#ifdef DEBUG_CREATE_DEBUG_DEVICE
    flags = D3D11_CREATE_DEVICE_DEBUG/* | D3D11_CREATE_DEVICE_DEBUGGABLE*/;
#endif

    if (FAILED(hr = D3D11CreateDevice(
        NULL, // default adapter
        D3D_DRIVER_TYPE_HARDWARE,
        NULL,
        flags,
        &featureLevels,
        1,
        D3D11_SDK_VERSION,
        &m_device,
        &featureLevel,
        &m_immediateContext)))
    {
        assert(false);
    }

#if defined(DEBUG_CREATE_DEBUG_DEVICE) && defined(DEBUG_BREAK_ON_ERROR)
    ID3D11Debug* debugDev;
    if (SUCCEEDED(m_device->QueryInterface(__uuidof(ID3D11Debug), reinterpret_cast<void**>(&debugDev))))
    {
        ID3D11InfoQueue *d3dInfoQueue = nullptr;
        if (SUCCEEDED(debugDev->QueryInterface(__uuidof(ID3D11InfoQueue), (void**)&d3dInfoQueue)))
        {
            d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_CORRUPTION, true);
            d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_ERROR, true);
#ifdef DEBUG_BREAK_ON_WARNING
            d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_WARNING, true);
#endif

            d3dInfoQueue->Release();
        }

        debugDev->Release();
    }
#endif
}

void DX11Globals::PopulateSwapChainDesc(DXGI_SWAP_CHAIN_DESC& sd)
{
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 1;
    sd.BufferDesc.Width = m_width;
    sd.BufferDesc.Height = m_height;
#if 0 // debug
    sd.BufferDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
#elif defined(SRGB_PRESENT)
    sd.BufferDesc.Format = SRGBiseFormat(DXGI_FORMAT_R8G8B8A8_UNORM);
#else
    sd.BufferDesc.Format = /*SRGBiseFormat*/(DXGI_FORMAT_R8G8B8A8_UNORM); // << i think this SRGBiseFormat might actually be wrong. vulkan doesn't detect an srgb back buffer
#endif

    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = m_hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    // scd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;     // allow full-screen switching http://www.directxtutorial.com/Lesson.aspx?lessonid=11-4-4
}

void DX11Globals::CreateSwapChain(HWND hWnd)
{
    HRESULT hr;

    IDXGIDevice* dxgiDevice;
    hr = m_device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice);
    assert(hr == S_OK);

    IDXGIAdapter* dxgiAdapter;
    hr = dxgiDevice->GetParent(__uuidof(IDXGIAdapter), (void**)&dxgiAdapter);
    assert(hr == S_OK);

    IDXGIFactory* dxgiFactory;
    hr = dxgiAdapter->GetParent(__uuidof(IDXGIFactory), (void**)&dxgiFactory);
    assert(hr == S_OK);

    DXGI_SWAP_CHAIN_DESC sd;
    PopulateSwapChainDesc(sd);
    hr = dxgiFactory->CreateSwapChain(m_device, &sd, &m_swapChain);
    assert(hr == S_OK);

    dxgiFactory->Release();
    dxgiAdapter->Release();
    dxgiDevice->Release();
}

void DX11Globals::DestroySwapChain()
{
    m_swapChain->Release();
}

void DX11Globals::CreateEventMarkerInterface()
{
    HRESULT hr = m_immediateContext->QueryInterface(__uuidof(ID3DUserDefinedAnnotation), reinterpret_cast<void**>(&m_annotation));
    if (!SUCCEEDED(hr))
        Log("failed to create ID3DUserDefinedAnnotation"); // apparently fails pre-win7
}

// https://msdn.microsoft.com/en-gb/library/windows/desktop/bb205074(v=vs.85).aspx
// refer to this when we want to read from depth buffer (affects Format and BindFlags)
void DX11Globals::CreateDefaultDepthBuffer()
{
    m_mainDepthStencilTexture = (DX11DepthStencilTexture*)g_device->CreateDepthBuffer(ResourceName("DefaultDepthBuffer"), m_width, m_height);
}

void DX11Globals::DestroyDefaultDepthBuffer()
{
    m_immediateContext->OMSetDepthStencilState(NULL, 0); // failed attempt to fix intref
    TextureManager::Free(m_mainDepthStencilTexture);
}

void DX11Globals::CreateBackBuffer()
{
    // http://www.directxtutorial.com/Lesson.aspx?lessonid=11-4-3
    // set output

    // get the address of the back buffer
    ID3D11Texture2D *backBuffer;
    m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&backBuffer);

    D3D11_TEXTURE2D_DESC desc;
    backBuffer->GetDesc(&desc);

    // use the back buffer address to create the render target
    m_backBuffer = (DX11RenderTargetTexture*)g_device->InternalCreateRenderTarget(ResourceName("BackBuffer"), desc.Width, desc.Height, 1, desc.Format, 1, backBuffer, true);
}

void DX11Globals::DestroyBackBuffer()
{
    TextureManager::Free(m_backBuffer);
}

void DX11Globals::Attach()
{
    m_frameWriteIndex = 0;
}

void DX11Globals::Detach()
{
}

void DX11Globals::SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil, const bool readOnlyDepthStencil)
{
    ClearShaderResources(); // workaround for depth buffer left set as an srv

    ID3D11RenderTargetView* rtView[MaxRenderTargets] = { 0 };
    assert(numRenderTargets <= MaxRenderTargets);

    for (unsigned int i = 0; i < numRenderTargets; ++i)
    {
        Texture* renderTarget = renderTargets[i];

        if (renderTarget)
        {
            assert(renderTarget->GetType() == Texture::RenderTarget);
            DX11RenderTargetTexture* deviceTarget = (DX11RenderTargetTexture*)renderTarget;

            assert(deviceTarget);
            rtView[i] = deviceTarget->m_renderTargetView;
        }
    }

    ID3D11DepthStencilView* dsView = NULL;
    if (depthStencil)
    {
        DX11DepthStencilTexture* deviceDepthStencil = (DX11DepthStencilTexture*)depthStencil;

        assert(depthStencil->GetType() == Texture::DepthBuffer);
        dsView = readOnlyDepthStencil ? deviceDepthStencil->m_depthStencilViewReadOnly : deviceDepthStencil->m_depthStencilView;
    }

    InternalSetRenderTargets(MaxRenderTargets, &rtView[0], dsView);
}

void DX11Globals::InternalSetRenderTargets(UINT numViews, ID3D11RenderTargetView *const *ppRenderTargetViews, ID3D11DepthStencilView *pDepthStencilView)
{
    m_currentRenderTargets.m_numTargets = numViews;
    memcpy(m_currentRenderTargets.m_rtView, ppRenderTargetViews, sizeof(ID3D11RenderTargetView*) * numViews);
    m_currentRenderTargets.m_depthStencilView = pDepthStencilView;

    m_immediateContext->OMSetRenderTargets(numViews, ppRenderTargetViews, pDepthStencilView); // only this should directly call OMSetRenderTargets() or Clear() won't work

    // Set the viewport (guess, also very clunky)
    ID3D11Resource* resource = NULL;
    ppRenderTargetViews[0]->GetResource(&resource);

    ID3D11Texture2D* tex2D = NULL;
    resource->QueryInterface(__uuidof(ID3D11Texture2D), (LPVOID*)&tex2D);

    D3D11_TEXTURE2D_DESC texDesc;
    tex2D->GetDesc(&texDesc);

    D3D11_VIEWPORT viewport;
    ZeroMemory(&viewport, sizeof(D3D11_VIEWPORT));

    viewport.TopLeftX = 0;
    viewport.TopLeftY = 0;
    viewport.Width = (FLOAT)texDesc.Width;
    viewport.Height = (FLOAT)texDesc.Height;
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;

    InternalSetViewport(viewport);

    tex2D->Release();
    resource->Release();
}

void DX11Globals::SetupViewport()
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

    InternalSetViewport(viewport);
}

void DX11Globals::InternalSetViewport(const D3D11_VIEWPORT& viewport)
{
    m_immediateContext->RSSetViewports(1, &viewport);

    // update some cache variables
    m_viewportRect.left = (LONG)(viewport.TopLeftX);
    m_viewportRect.top = (LONG)(viewport.TopLeftY);
    m_viewportRect.right = (LONG)(viewport.TopLeftX + viewport.Width);
    m_viewportRect.bottom = (LONG)(viewport.TopLeftY + viewport.Height);

    // update scissor rect from m_viewportRect
    SetDefaultScissor();
}

void DX11Globals::CreateConstantBuffers()
{
    m_perViewConstantBuffer = DX11ConstantBuffer::Create(m_device, std::string("devicePerFrameVCB"), NULL, sizeof(PerViewConstantBuffer), true);

    m_perObjectVertexConstantBuffer = DX11ConstantBuffer::Create(m_device, std::string("devicePerObjectVCB"), NULL, sizeof(Device::PerObjectVertexConstantBuffer), true);
    m_perObjectPixelConstantBuffer = DX11ConstantBuffer::Create(m_device, std::string("devicePerObjectPCB"), NULL, sizeof(Device::PerObjectPixelConstantBuffer), true);

    m_lightingPixelConstantBuffer = DX11ConstantBuffer::Create(m_device, std::string("deviceLightingPCB"), NULL, sizeof(DeviceMultiLightData), true);

    m_boneMatrixConstantBuffer = DX11ConstantBuffer::Create(m_device, std::string("deviceBoneMatrixPCB"), NULL, sizeof(DirectX::XMMATRIX) * Device::MaxBonesPerMesh, true);

    /* set some default lights
    DirectX::XMFLOAT3 ambientLight = DirectX::XMFLOAT3(0.2f, 0.2f, 0.2f);

    Light dirLight;
    dirLight.mVector = DirectX::XMFLOAT3(0, 0, -1);
    dirLight.mIsDirectional = true;
    dirLight.mColour = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f);
    const Light* sceneLights[] = { &dirLight };

    SetGlobalLights(ambientLight, sceneLights, sizeof(sceneLights) / sizeof(sceneLights[0]));*/
}

void DX11Globals::CreateNullTextureAndSampler()
{
    m_nullTexture = g_device->CreateRenderTarget(ResourceName("NullTexture"), 1, 1, 1, DeviceRenderTargetFormat_ARGB_U8);

    TextureSamplerSetup tsSetup;
    m_nullSampler = g_device->CreateTextureSampler(tsSetup, 1); // TODO: CreateTextureSampler should probably take a ResourceName (also we should probably expose a default interpolating sampler)
}

bool DX11Globals::IsWindowRectUpToDate(UINT& width, UINT& height)
{
    RECT rect;
    GetClientRect(m_hWnd, &rect);

    height = rect.bottom - rect.top;
    width = rect.right - rect.left;

    return (width == m_width && height == m_height);
}

void DX11Globals::RecreateSwapChain(UINT newWidth, UINT newHeight)
{
    DestroyBackBuffer();
    DestroyDefaultDepthBuffer();
    DestroySwapChain();

    m_width = newWidth;
    m_height = newHeight;

    CreateSwapChain(m_hWnd);
    CreateDefaultDepthBuffer();
    CreateBackBuffer();

    SetupViewport();
    SetDefaultScissor();
}

void DX11Globals::SetDefaultScissor()
{
    m_immediateContext->RSSetScissorRects(1, &m_viewportRect);
}

void DX11Globals::BeginFrame()
{
    FrameStartQueries();
}

void DX11Globals::BeginView()
{
    memset(m_globalSRV, 0, sizeof(m_globalSRV));
    memset(m_globalSampler, 0, sizeof(m_globalSampler));
}

void DX11Globals::ClearCurrentDepthStencil()
{
    m_immediateContext->ClearDepthStencilView(m_currentRenderTargets.m_depthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}

void DX11Globals::ClearShaderResources()
{
    ID3D11ShaderResourceView* srv[MaxRenderTargets];
    memset(&srv, 0, sizeof(srv));

    m_immediateContext->VSSetShaderResources(0, MaxRenderTargets, m_globalSRV[ShaderType_Vert]);
    m_immediateContext->PSSetShaderResources(0, MaxRenderTargets, m_globalSRV[ShaderType_Frag]);
}

void DX11Globals::GetGlobalShaderResources(ShaderType shaderType, ID3D11ShaderResourceView** srv, ID3D11SamplerState** sampler, const size_t maxSlots)
{
    assert(shaderType < num_ShaderType);
    memcpy(srv, &m_globalSRV[shaderType][0], maxSlots * sizeof(ID3D11ShaderResourceView*));
    memcpy(sampler, &m_globalSampler[shaderType][0], maxSlots * sizeof(ID3D11SamplerState*));
}

void DX11Globals::SetShaderResources(ShaderType shaderType, ID3D11ShaderResourceView* const* srvs, ID3D11SamplerState* const* samplers, const UINT num)
{
    switch (shaderType)
    {
    case ShaderType_Vert:
        m_immediateContext->VSSetShaderResources((UINT)0, num, srvs);
        m_immediateContext->VSSetSamplers((UINT)0, num, samplers);
        break;
    case ShaderType_Frag:
        m_immediateContext->PSSetShaderResources((UINT)0, num, srvs);
        m_immediateContext->PSSetSamplers((UINT)0, num, samplers);
        break;
    default:
        assert(false);
    }
}

void DX11Globals::SetVertexConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->VSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void DX11Globals::SetPixelConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->PSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void DX11Globals::SetGlobalBuffer(const Device::GlobalBufferType bufferType, StructuredBuffer* structuredBuffer)
{
    DX11StructuredBuffer* deviceStructuredBuffer = (DX11StructuredBuffer*)structuredBuffer;

    switch (bufferType)
    {
    case Device::GlobalBufferType_BoneMatrices:
        // t9 in vertex shader (fairly mad number because i wasn't expcting to use textures for structured buffers)
        m_globalSRV[ShaderType_Vert][Device::VertexConstantBufferID_GlobalBuffer] = deviceStructuredBuffer->m_shaderResourceView;
        break;
    }
}

void* DX11Globals::MapGenericBuffer(DX11Buffer* buffer)
{
    D3D11_MAPPED_SUBRESOURCE resource;
    HRESULT hr = m_immediateContext->Map(buffer->m_d3dBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &resource);
    assert(SUCCEEDED(hr));

    return resource.pData;
}

void DX11Globals::UnmapGenericBuffer(DX11Buffer* buffer)
{
    m_immediateContext->Unmap(buffer->m_d3dBuffer, 0);
}

// TODO: this is excessive, we can split object from view/proj at the cost of an extra multiply in the vertex shader
void DX11Globals::BuildPerObjectVertexConstantBuffer(Device::PerObjectVertexConstantBuffer* cb, const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    cb->m_world =
        XMMatrixTranspose(worldMatrix);

    cb->m_worldView =
        XMMatrixTranspose(
            worldMatrix *
            camera->GetViewMatrix());

    cb->m_worldViewProjection =
        XMMatrixTranspose(
            worldMatrix *
            camera->GetViewMatrix() *
            camera->GetProjMatrix());
}

template<typename T>
class ConstantBufferMapHelper
{
public:
    ConstantBufferMapHelper(ConstantBuffer* cb) : m_constantBuffer(cb) { m_data = (T*)gDX11.MapGenericBuffer((DX11ConstantBuffer*)cb); }
    ~ConstantBufferMapHelper() { gDX11.UnmapGenericBuffer((DX11ConstantBuffer*)m_constantBuffer); }

    T* GetData() { return m_data; }
private:
    ConstantBuffer* m_constantBuffer;
    T* m_data;
};

void DX11Globals::SetCamera(Camera* camera)
{
    // moved from SetPerViewConstants(), to match vulkan
    {
        ConstantBufferMapHelper<PerViewConstantBuffer> vertex(m_perViewConstantBuffer);
        PerViewConstantBuffer* cb = vertex.GetData();

        cb->m_view = DirectX::XMMatrixTranspose(camera->GetViewMatrix());
        cb->m_proj = DirectX::XMMatrixTranspose(camera->GetProjMatrix());

        cb->m_invView = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix()));
        cb->m_invProj = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetProjMatrix()));

        //calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https ://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
        float zNear = camera->GetZNear();
        float zFar = camera->GetZFar();

        cb->m_depthPlanes.x = zFar / (zFar - zNear);
        cb->m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

        cb->m_specPowerRange.x = Device::s_specPowerRangeMin;
        cb->m_specPowerRange.y = Device::s_specPowerRangeMax;
    }
    SetVertexConstantBuffer(Device::VertexConstantBufferID_PerFrame, m_perViewConstantBuffer);
    SetPixelConstantBuffer(Device::PixelConstantBufferID_PerFrame, m_perViewConstantBuffer);
}

void DX11Globals::SetLightingPixelConstantBuffer(const DeviceMultiLightData& cbData)
{
    DeviceMultiLightData* data = (DeviceMultiLightData*)MapGenericBuffer((DX11ConstantBuffer*)m_lightingPixelConstantBuffer);
    memcpy(data, &cbData, sizeof(cbData));
    UnmapGenericBuffer((DX11ConstantBuffer*)m_lightingPixelConstantBuffer);

    SetPixelConstantBuffer(Device::PixelConstantBufferID_Lighting, m_lightingPixelConstantBuffer);
}

void DX11Globals::SetObjectRenderData(const ObjectRenderData& renderData, const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    {
        ConstantBufferMapHelper<Device::PerObjectVertexConstantBuffer> vertex(m_perObjectVertexConstantBuffer);
        Device::PerObjectVertexConstantBuffer* cb = vertex.GetData();
        BuildPerObjectVertexConstantBuffer(cb, worldMatrix, camera);
    }
    SetVertexConstantBuffer(Device::VertexConstantBufferID_PerObjectGeneric, m_perObjectVertexConstantBuffer);

    {
        ConstantBufferMapHelper<Device::PerObjectPixelConstantBuffer> pixel(m_perObjectPixelConstantBuffer);
        Device::PerObjectPixelConstantBuffer* cb = pixel.GetData();
        cb->m_opacity = renderData.m_opacity;
    }
    SetPixelConstantBuffer(Device::PixelConstantBufferID_PerObjectGeneric, m_perObjectPixelConstantBuffer);
}

void DX11Globals::PrePresent()
{
    WriteNextTimestamp("frame end");
}

void DX11Globals::PostPresent()
{
    FrameEndQueries();
}

// query code based on http://reedbeta.com/blog/gpu-profiling-101/
void DX11Globals::CreateQueries()
{
    D3D11_QUERY_DESC queryDesc;
    queryDesc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
    queryDesc.MiscFlags = 0;

    for (size_t f = 0; f < QueryPoolRingBufferSize; ++f)
    {
        FrameQuery& frameQuery = m_frameQuery[f];
        HRESULT hres;

        queryDesc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
        hres = m_device->CreateQuery(&queryDesc, &frameQuery.m_disjointQuery);
        assert(SUCCEEDED(hres));

        queryDesc.Query = D3D11_QUERY_TIMESTAMP;
        frameQuery.m_queryIndex = 0;
        for (size_t q = 0; q < FrameQuery::MaxQueries; ++q)
        {
            hres = m_device->CreateQuery(&queryDesc, &frameQuery.m_query[q]);
            assert(SUCCEEDED(hres));
        }
    }
}

void DX11Globals::DestroyQueries()
{
    for (size_t f = 0; f < QueryPoolRingBufferSize; ++f)
    {
        FrameQuery& frameQuery = m_frameQuery[f];

        for (size_t i = 0; i < FrameQuery::MaxQueries; ++i)
            frameQuery.m_query[i]->Release();
    }
}

void DX11Globals::WriteNextTimestamp(const char* name)
{
    FrameQuery& frameQuery = m_frameQuery[m_frameWriteIndex];
    
    int& writeQueryIndex = frameQuery.m_queryIndex;
    assert(writeQueryIndex < FrameQuery::MaxQueries);

    ID3D11Query* query = frameQuery.m_query[writeQueryIndex];
    frameQuery.m_queryName[writeQueryIndex] = name;
    writeQueryIndex++;

    m_immediateContext->End(query);
}

void DX11Globals::FrameStartQueries()
{
    ReadQueryResults();

    FrameQuery& frameQuery = m_frameQuery[m_frameWriteIndex];
    frameQuery.m_queryIndex = 0;
    
    // if you get the following error here
    // "D3D11 WARNING: ID3D11DeviceContext::Begin: Begin is being invoked on a Query, where the previous results have not been obtained with GetData. This is valid; but unusual."
    // then QueryPoolRingBufferSize isn't high enough
    // frame times shoot up when this is happening
    m_immediateContext->Begin(frameQuery.m_disjointQuery);
}

void DX11Globals::FrameEndQueries()
{
    FrameQuery& frameQuery = m_frameQuery[m_frameWriteIndex];
    m_immediateContext->End(frameQuery.m_disjointQuery);
}

void DX11Globals::ReadQueryResults()
{
    size_t readIndex = (m_frameWriteIndex + QueryPoolRingBufferSize - 1) % QueryPoolRingBufferSize;
    FrameQuery& frameQuery = m_frameQuery[readIndex];
    HRESULT hres;

    D3D10_QUERY_DATA_TIMESTAMP_DISJOINT disjoint;
    bool ok = true;

    // largely necessary due to ring buffer
    // but we need to do it during re-attach
    while (m_immediateContext->GetData(frameQuery.m_disjointQuery, nullptr, 0, 0) == S_FALSE)
    {
        Log("waiting for frame data\n");
        Sleep(1);
    }

    // get the disjoint, to see if we'll get valid frame
    hres = m_immediateContext->GetData(frameQuery.m_disjointQuery, &disjoint, sizeof(disjoint), 0);
    if (!SUCCEEDED(hres) || disjoint.Disjoint)
        ok = false;

    // get the frame data
    // we must GetData() regardless of previous error
    UINT64 data[FrameQuery::MaxQueries];
    for (size_t i = 0; i < frameQuery.m_queryIndex; ++i)
    {
        HRESULT hres = m_immediateContext->GetData(frameQuery.m_query[i], &data[i], sizeof(data[i]), 0);
        assert(SUCCEEDED(hres));
    }

    // only populate if valid
    if (ok)
    {
        m_passTimings.clear();
        for (int i = 0; i < frameQuery.m_queryIndex - 1; ++i)
        {
            UINT64 time = data[i + 1] - data[i];
            time /= (UINT64)disjoint.Frequency / (1000 * 1000);

            PassTiming timing;
            timing.name = frameQuery.m_queryName[i];
            timing.time = (uint32_t)time;

            m_passTimings.push_back(timing);
        }
    }

    m_frameWriteIndex = (m_frameWriteIndex + 1) % QueryPoolRingBufferSize;
}
