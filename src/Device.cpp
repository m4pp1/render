// TOOO: should break context stuff out into own class, per d3d abstraction?

#include "stdafx.h"
#include "Device.h"
#include "Shader.h"
#include "Camera.h"
#include "VertexBuffer.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"

#include "contrib/DirectXTex/src/WICTextureLoader.h" // something portable accross win7 to win10 which also supports jpg
#include "contrib/DirectXTex/src/DirectXTex.h"

#pragma comment(lib, "D3D11.lib")

Device* Device::sm_device = NULL;

Device::Device(HWND hWnd)
    :   m_activeCamera(NULL)
{
    assert(!sm_device);
    sm_device = this;

    CreateSwapChain(hWnd);
    SetupBackBuffer();
    SetupViewport();
    CreateConstantBuffer();
    CreateNullCamera();
    CreateDefaultState();

    m_materialManager = new MaterialManager;
    m_textureManager = new TextureManager;
}

Device::~Device()
{
    delete m_nullCamera;

    m_defaultState->Release();
    m_constantBuffer->Release();
    m_backBuffer->Release();
    m_swapChain->Release();
    m_immediateContext->Release();
    m_device->Release();

    delete m_textureManager;
    delete m_materialManager;

    assert(sm_device);
    sm_device = NULL;
}

void Device::CreateSwapChain(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 1;
    sd.BufferDesc.Width = Width;
    sd.BufferDesc.Height = Height;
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
#if defined( DEBUG ) || defined( _DEBUG )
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

void Device::SetupBackBuffer()
{
    // http://www.directxtutorial.com/Lesson.aspx?lessonid=11-4-3
    // set output

    // get the address of the back buffer
    ID3D11Texture2D *backBuffer;
    m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&backBuffer);

    // use the back buffer address to create the render target
    m_device->CreateRenderTargetView(backBuffer, NULL, &m_backBuffer);
    backBuffer->Release();

    // set the render target as the back buffer (seems lame to keep this set)
    m_immediateContext->OMSetRenderTargets(1, &m_backBuffer, NULL);
}

void Device::SetupViewport()
{
    // Set the viewport
    D3D11_VIEWPORT viewport;
    ZeroMemory(&viewport, sizeof(D3D11_VIEWPORT));

    viewport.TopLeftX = 0;
    viewport.TopLeftY = 0;
    viewport.Width = Width;
    viewport.Height = Height;

    m_immediateContext->RSSetViewports(1, &viewport);
}

void Device::CreateConstantBuffer()
{
    D3D11_BUFFER_DESC cbDesc;
    cbDesc.ByteWidth = sizeof(ConstantBuffer);
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    cbDesc.MiscFlags = 0;
    cbDesc.StructureByteStride = 0;

    HRESULT hr = m_device->CreateBuffer(&cbDesc, NULL, &m_constantBuffer);
    assert(SUCCEEDED(hr));
}

void Device::CreateNullCamera()
{
    Camera::PerspectiveVars nullPerspectiveVars;
    nullPerspectiveVars.m_fovy = Width / Height;
    m_nullCamera = new Camera;
    m_nullCamera->SetPerspectiveVars(nullPerspectiveVars);

    SetWorldMatrix(DirectX::XMMatrixIdentity());

    UpdateCameraVars();
}

void Device::CreateDefaultState()
{
    // disable culling

    // nb. defaults taken from https://msdn.microsoft.com/en-us/library/windows/desktop/hh404489(v=vs.85).aspx
    D3D11_RASTERIZER_DESC desc;
    desc.FillMode = D3D11_FILL_SOLID;
    desc.CullMode = D3D11_CULL_NONE;
    desc.FrontCounterClockwise = FALSE;
    desc.DepthBias = 0;
    desc.SlopeScaledDepthBias = 0.0f;
    desc.DepthBiasClamp = 0.0f;
    desc.DepthClipEnable = TRUE;
    desc.ScissorEnable = FALSE;
    desc.MultisampleEnable = FALSE;
    desc.AntialiasedLineEnable = FALSE;

    HRESULT hr = m_device->CreateRasterizerState(&desc, &m_defaultState);
    assert(SUCCEEDED(hr));

    m_immediateContext->RSSetState(m_defaultState);
}

ID3D11ShaderResourceView* Device::LoadTexture(LPCTSTR srcFile)
{
    ID3D11ShaderResourceView* view;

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

        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
        viewDesc.Format = meta.format;
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        viewDesc.Texture2D.MipLevels = (UINT)meta.mipLevels;
        viewDesc.Texture2D.MostDetailedMip = 0;

        hr = m_device->CreateShaderResourceView(dxTexture, &viewDesc, &view);
        assert(SUCCEEDED(hr));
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

        texture->Release(); // hoping the view will keep a ref to the texture so this will be safe
    }

    return view;
}

ID3D11SamplerState* Device::CreateSamplerState(const D3D11_SAMPLER_DESC& desc)
{
    ID3D11SamplerState* state = NULL;
    HRESULT hr = m_device->CreateSamplerState(&desc, &state);

    if (SUCCEEDED(hr))
        return state;

    assert(false);
    return NULL;
}

// semantics: https://msdn.microsoft.com/en-us/library/windows/desktop/bb509647(v=vs.85).aspx
ID3D11InputLayout* Device::CreateLayout(D3D11_INPUT_ELEMENT_DESC* layout, UINT numLayout, class ShaderCode* vertexShaderCode)
{
    ID3D11InputLayout* inputLayout;

    HRESULT hRes = m_device->CreateInputLayout(
        layout,
        numLayout,
        vertexShaderCode->GetBufferPointer(),
        vertexShaderCode->GetBufferSize(),
        &inputLayout);

    assert(hRes == S_OK);

    return inputLayout;
}

VertexBuffer* Device::CreateVertexBuffer(const void* data, const UINT structSize, const UINT num, ID3D11InputLayout* layout)
{
    // Fill in a buffer description.
    D3D11_BUFFER_DESC bufferDesc;
    bufferDesc.Usage = D3D11_USAGE_DEFAULT;
    bufferDesc.ByteWidth = structSize * num;
    bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bufferDesc.CPUAccessFlags = 0;
    bufferDesc.MiscFlags = 0;
    bufferDesc.StructureByteStride = structSize;

    // Fill in the subresource data.
    D3D11_SUBRESOURCE_DATA InitData;
    InitData.pSysMem = data;
    InitData.SysMemPitch = 0;
    InitData.SysMemSlicePitch = 0;

    // Create the vertex buffer.
    ID3D11Buffer* dxVertexBuffer;
    HRESULT hr = m_device->CreateBuffer(&bufferDesc, &InitData, &dxVertexBuffer);
    
    if (SUCCEEDED(hr))
    {
        return new VertexBuffer(layout, structSize, dxVertexBuffer);
    }

    assert(false);
    return NULL;
}

ID3D11Buffer* Device::CreateIndexBuffer(const void* data, const UINT num)
{
    // Fill in a buffer description.
    D3D11_BUFFER_DESC bufferDesc;
    bufferDesc.Usage = D3D11_USAGE_DEFAULT;
    bufferDesc.ByteWidth = sizeof(UINT32) * num;
    bufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    bufferDesc.CPUAccessFlags = 0;
    bufferDesc.MiscFlags = 0;

    // Fill in the subresource data.
    D3D11_SUBRESOURCE_DATA InitData;
    InitData.pSysMem = data;
    InitData.SysMemPitch = 0;
    InitData.SysMemSlicePitch = 0;

    // Create the vertex buffer.
    ID3D11Buffer* indexBuffer;
    HRESULT hr = m_device->CreateBuffer(&bufferDesc, &InitData, &indexBuffer);

    if (SUCCEEDED(hr))
    {
        return indexBuffer;
    }

    assert(false);
    return NULL;
}

ID3D11VertexShader* Device::CreateVertexShader(ShaderCode* shaderCode)
{
    assert(shaderCode);
    assert(shaderCode->GetType() == ShaderCode::Vertex);
    ID3D11VertexShader* shader;
    HRESULT hr = m_device->CreateVertexShader(
        shaderCode->GetBufferPointer(),
        shaderCode->GetBufferSize(),
        NULL,
        &shader);

    if (SUCCEEDED(hr))
        return shader;

    assert(false);
    return NULL;
}

ID3D11PixelShader* Device::CreatePixelShader(ShaderCode* shaderCode)
{
    assert(shaderCode);
    assert(shaderCode->GetType() == ShaderCode::Pixel);
    ID3D11PixelShader* shader;
    HRESULT hr = m_device->CreatePixelShader(
        shaderCode->GetBufferPointer(),
        shaderCode->GetBufferSize(),
        NULL,
        &shader);

    if (SUCCEEDED(hr))
        return shader;

    assert(false);
    return NULL;
}

void Device::Clear()
{
    float clearColour[4] = { 0.0f, 0.2f, 0.4f, 1.0f };
    m_immediateContext->ClearRenderTargetView(m_backBuffer, clearColour); // D3DXCOLOR(rgba) should work?
}

void Device::SetVertexShader(ID3D11VertexShader* shader)
{
    m_immediateContext->VSSetShader(shader, NULL, 0);
}

void Device::SetPixelShader(ID3D11PixelShader* shader)
{
    m_immediateContext->PSSetShader(shader, NULL, 0);
}

void Device::SetVertexBuffer(VertexBuffer* vertexBuffer)
{
    // https://msdn.microsoft.com/en-us/library/windows/desktop/bb205117(v=vs.85).aspx#Create_Input_Buffers
    UINT stride = vertexBuffer->m_layoutStride;
    UINT offset = 0;

    ID3D11Buffer* dxBuffer = vertexBuffer->m_vertexBuffer;
    m_immediateContext->IASetVertexBuffers(
        0,              // the first input slot for binding
        1,              // the number of buffers in the array
        &dxBuffer,      // the array of vertex buffers
        &stride,        // array of stride values, one for each buffer
        &offset);       // array of offset values, one for each buffer

    // Set the input layout
    m_immediateContext->IASetInputLayout(vertexBuffer->m_layout);
}

void Device::SetIndexBuffer(ID3D11Buffer* indexBuffer)
{
    m_immediateContext->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);
}

void Device::SetTopology(D3D_PRIMITIVE_TOPOLOGY topology)
{
    m_immediateContext->IASetPrimitiveTopology(topology);
}

void Device::SetCamera(Camera* camera)
{
    m_activeCamera = camera;
    UpdateCameraVars();
}

void Device::SetWorldMatrix(const DirectX::XMMATRIX& worldMatrix)
{
    m_worldMatrix = worldMatrix; // DirectX::XMStoreFloat4x4(&m_worldMatrix, worldMatrix);
    UpdateCameraVars();
}

void Device::SetMaterial(Material* material)
{
    assert(material);
    Texture* texture = material->m_diffuseTexture;
    if (texture)
    {
        m_immediateContext->PSSetSamplers(0, 1, &material->m_diffuseState);
        m_immediateContext->PSSetShaderResources(0, 1, &texture->m_view);
    }
}

void Device::UpdateCameraVars()
{
    Camera* camera = GetCamera();

    D3D11_MAPPED_SUBRESOURCE subResource;
    m_immediateContext->Map(m_constantBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &subResource);
    {
        ConstantBuffer* cb = (ConstantBuffer*)subResource.pData;
        cb->m_world = m_worldMatrix;
        cb->m_worldViewProjection = 
            XMMatrixTranspose(  // ?
                m_worldMatrix *
                DirectX::XMLoadFloat4x4(&camera->m_viewMatrix) *
                DirectX::XMLoadFloat4x4(&camera->m_perspectiveMatrix));
    }
    m_immediateContext->Unmap(m_constantBuffer, 0);

    m_immediateContext->VSSetConstantBuffers(0, 1, &m_constantBuffer);
}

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
    m_swapChain->Present(1, 0);
}