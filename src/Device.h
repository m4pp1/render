#pragma once
#include <D3D11.h>

class Device
{
public:
    static const int Width = 640;
    static const int Height = 480;

    Device(HWND hWnd);
    ~Device();
    
    float GetAspect() const { return Width / Height; }

    ID3D11InputLayout* CreateLayout(D3D11_INPUT_ELEMENT_DESC* layout, UINT numLayout, class ShaderCode* vertexShaderCode);
    class VertexBuffer* CreateVertexBuffer(const void* data, const UINT structSize, const UINT num, ID3D11InputLayout* layout);
    ID3D11VertexShader* CreateVertexShader(class ShaderCode* shaderCode);
    ID3D11PixelShader* CreatePixelShader(class ShaderCode* shaderCode);

    void Clear();

    void Set(class Camera* camera);
    void Set(VertexBuffer* vertexBuffer);
    void SetVertexShader(struct ID3D11VertexShader* shader);
    void SetPixelShader(struct ID3D11PixelShader* shader);
    void Set(D3D_PRIMITIVE_TOPOLOGY topology);

    void SetWorldMatrix(const DirectX::XMMATRIX& worldMatrix);
    void Draw(UINT VertexCount, UINT StartVertexLocation);

    void Present();

private:
    void CreateSwapChain(HWND hWnd);
    void SetupBackBuffer();
    void SetupViewport();
    void CreateConstantBuffer();
    void CreateNullCamera();

    IDXGISwapChain* m_swapChain;
    ID3D11Device* m_device;
    ID3D11DeviceContext* m_immediateContext;
    ID3D11RenderTargetView* m_backBuffer;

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
};