#pragma once
#include <D3D11.h>

class Device
{
public:
    static const int Width = 640;
    static const int Height = 480;

    Device(HWND hWnd);
    ~Device();

    ID3D11InputLayout* CreateLayout(D3D11_INPUT_ELEMENT_DESC* layout, UINT numLayout, class ShaderCode* vertexShaderCode);
    class VertexBuffer* CreateVertexBuffer(const void* data, const UINT structSize, const UINT num, ID3D11InputLayout* layout);
    ID3D11VertexShader* CreateVertexShader(class ShaderCode* shaderCode);
    ID3D11PixelShader* CreatePixelShader(class ShaderCode* shaderCode);

    void Clear();

    void Set(VertexBuffer* vertexBuffer);
    void SetVertexShader(struct ID3D11VertexShader* shader);
    void SetPixelShader(struct ID3D11PixelShader* shader);
    void Set(D3D_PRIMITIVE_TOPOLOGY topology);
    void Draw(UINT VertexCount, UINT StartVertexLocation);

    void Present();

private:
    IDXGISwapChain* m_swapChain;
    ID3D11Device* m_device;
    ID3D11DeviceContext* m_immediateContext;
    ID3D11RenderTargetView* m_backBuffer;
    ID3D11ClassLinkage* m_nullLinkage;
};