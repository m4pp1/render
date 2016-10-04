// TOOO: should break context stuff out into own class, per d3d abstraction?

#include "stdafx.h"
#include "Device.h"
#include "Shader.h"
#include "Camera.h"
#include "VertexBuffer.h"

#pragma comment(lib, "D3D11.lib")

Device::Device(HWND hWnd)
    :   m_activeCamera(NULL)
{
    CreateSwapChain(hWnd);
    SetupBackBuffer();
    SetupViewport();
    CreateConstantBuffer();
    CreateNullCamera();
}

Device::~Device()
{
    delete m_nullCamera;

    m_constantBuffer->Release();
    m_backBuffer->Release();
    m_swapChain->Release();
    m_immediateContext->Release();
    m_device->Release();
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

void Device::Set(VertexBuffer* vertexBuffer)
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

void Device::Set(D3D_PRIMITIVE_TOPOLOGY topology)
{
    m_immediateContext->IASetPrimitiveTopology(topology);
}

void Device::Set(Camera* camera)
{
    m_activeCamera = camera;
    UpdateCameraVars();
}

void Device::SetWorldMatrix(const DirectX::XMMATRIX& worldMatrix)
{
    m_worldMatrix = worldMatrix; // DirectX::XMStoreFloat4x4(&m_worldMatrix, worldMatrix);
    UpdateCameraVars();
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

void Device::Present()
{
    m_swapChain->Present(1, 0);
}