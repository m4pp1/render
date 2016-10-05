#pragma once
#include <D3D11.h>

class Device
{
public:
    static const int Width = 640;
    static const int Height = 480;

    Device(HWND hWnd);
    ~Device();

    static Device* Get() { assert(sm_device); return sm_device; } // bit on the fence whether this is good or not, but we do need it in some weird places (eg. texture loading)
    
    float GetAspect() const { return Width / Height; }

    ID3D11InputLayout* CreateLayout(D3D11_INPUT_ELEMENT_DESC* layout, UINT numLayout, class ShaderCode* vertexShaderCode);
    class VertexBuffer* CreateVertexBuffer(const void* data, const UINT structSize, const UINT num, ID3D11InputLayout* layout);
    ID3D11Buffer* CreateIndexBuffer(const void* data, const UINT num);
    ID3D11VertexShader* CreateVertexShader(class ShaderCode* shaderCode);
    ID3D11PixelShader* CreatePixelShader(class ShaderCode* shaderCode);
    ID3D11ShaderResourceView* LoadTexture(LPCTSTR srcFile);
    ID3D11SamplerState* CreateSamplerState(const D3D11_SAMPLER_DESC& desc);

    void Clear();

    void SetCamera(class Camera* camera);
    void SetVertexBuffer(VertexBuffer* vertexBuffer);
    void SetIndexBuffer(ID3D11Buffer* indexBuffer);
    void SetVertexShader(struct ID3D11VertexShader* shader);
    void SetPixelShader(struct ID3D11PixelShader* shader);
    void SetTopology(D3D_PRIMITIVE_TOPOLOGY topology);
    void SetMaterial(class Material* material); // getting quite weird. reading data from the material here is strange. we're getting to the point where we should expose the underlying device, though that means we expose device-specific stuff to the Material interface

    void SetWorldMatrix(const DirectX::XMMATRIX& worldMatrix);
    void Draw(UINT vertexCount, UINT startVertexLocation);
    void DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation);

    void Present();

private:
    void CreateSwapChain(HWND hWnd);
    void SetupBackBuffer();
    void SetupViewport();
    void CreateConstantBuffer();
    void CreateNullCamera();
    void CreateDefaultState();

    static Device* sm_device;

    IDXGISwapChain* m_swapChain;
    ID3D11Device* m_device;
    ID3D11DeviceContext* m_immediateContext;
    ID3D11RenderTargetView* m_backBuffer;

    ID3D11RasterizerState* m_defaultState;

    // see cbPerObject in SimpleVertex.hlsl
    struct ConstantBuffer
    {
        DirectX::XMMATRIX m_worldViewProjection; // was XMFLOAT4X4
        DirectX::XMMATRIX m_world;
    };
    ID3D11Buffer* m_constantBuffer;

    Camera* GetCamera() { return m_activeCamera ? m_activeCamera : m_nullCamera; }
    void UpdateCameraVars();
    Camera* m_nullCamera;
    Camera* m_activeCamera;
    DirectX::XMMATRIX m_worldMatrix;

    class MaterialManager* m_materialManager;
    class TextureManager* m_textureManager;
};