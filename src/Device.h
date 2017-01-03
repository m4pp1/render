#pragma once
#include <DirectXMath.h>
#include "DebugUtil/ResourceName.h"

#define TANGENT_SPACE_LIGHTING

class VertexLayout;
class VertexLayoutSetup;
class VertexBuffer;
class IndexBuffer;
class ConstantBuffer;
class TextureSampler;
class TextureSamplerSetup;
class ShaderCode;
class ShaderCodeSetup;
class VertexShader;
class PixelShader;
class Camera;
class Texture;
class Material;
struct MaterialSetup;
class BlendState;
class BlendStateSetup;
class RasteriserState;
class RasteriserStateSetup;
class DepthStencilState;
class DepthStencilStateSetup;

class Device
{
public:
    friend class DX11Texture;

    static const unsigned int MaxInfluencesPerBone = 4;
    static const unsigned int MaxBonesPerMesh = 64;

    static const unsigned int SkinningVertexSlot = 2;

    Device(HWND hWnd, const unsigned int width, const unsigned int height);
    ~Device();

    static Device* Get() { assert(sm_device); return sm_device; } // bit on the fence whether this is good or not, but we do need it in some weird places (eg. texture loading)
    
    enum Topology
    {
        Topology_Points,
        Topology_TriList,
        Topology_TriStrip,
        Topology_LineList,

        num_Topology
    };

    const unsigned int GetWidth() const { return m_width; }
    const unsigned int GetHeight() const { return m_height; }
    float GetAspect() const { return (float)m_width / (float)m_height; }

    VertexLayout* CreateLayout(const VertexLayoutSetup& setup, ShaderCode* vertexShaderCode);
    VertexBuffer* CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, VertexLayout* layout, const bool isDynamic);
    IndexBuffer* CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num);
    ConstantBuffer* CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic);
    ShaderCode* Compile(const ShaderCodeSetup& setup);
    VertexShader* CreateVertexShader(ShaderCode* shaderCode);
    PixelShader* CreatePixelShader(ShaderCode* shaderCode);
    Texture* CreateTexture(const std::string& filename, const bool isCubeMap);
    Material* CreateMaterial(const MaterialSetup& setup);
    TextureSampler* CreateTextureSampler(const TextureSamplerSetup& samplerSetup);
    BlendState* CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup);
    RasteriserState* CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup);
    DepthStencilState* CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup);

    void* Map(VertexBuffer* vertexBuffer);
    void Unmap(VertexBuffer* vertexBuffer);

    void* Map(ConstantBuffer* constantBuffer);
    void Unmap(ConstantBuffer* constantBuffer);

    void Clear();

    void SetCamera(Camera* camera);

    struct PerObjectConstants
    {
        DirectX::XMFLOAT4   m_matDiffuseColour;
        DirectX::XMFLOAT4   m_matSpecularColourShininess; // .rgb = colour, .a = shininess
        DirectX::XMFLOAT4   m_oneOverHeightMapSize;
        DirectX::XMFLOAT4   m_matAmbientColour;
        float               m_reflectivity;
    };

    void SetPerFrameConstants();
    void SetPerObjectConstants(const DirectX::XMMATRIX& objectWorldMatrix, PerObjectConstants* perObjectConstants);

    void SetVertexBuffer(VertexBuffer* vertexBuffer);
    void SetIndexBuffer(IndexBuffer* indexBuffer);
    void SetVertexConstantBuffer(ConstantBuffer* constantBuffer, const UINT slot);
    void SetPixelConstantBuffer(ConstantBuffer* constantBuffer, const UINT slot);
    void SetVertexShader(VertexShader* shader);
    void SetPixelShader(PixelShader* shader);
    void SetTopology(Topology topology);
    void SetMaterial(Material* material);

    void PushBlendState(BlendState* state);
    void PopBlendState();

    void PushRasteriserState(RasteriserState* state);
    void PopRasteriserState();

    void PushDepthStencilState(DepthStencilState* state);
    void PopDepthStencilState();

    void PushDebugEvent(const char* text);
    void PopDebugEvent();

    void Draw(UINT vertexCount, UINT startVertexLocation);
    void DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation);

    void Present();

protected:
    struct ID3D11ShaderResourceView* LoadTexture(LPCTSTR srcFile);
    void PopulateDesc(struct ID3D11ShaderResourceView* view, struct D3D11_TEXTURE2D_DESC& desc);
    
private:
    void CreateSwapChain(HWND hWnd);
    void CreateEventMarkerInterface();
    void CreateDepthBuffer();
    void CreateBackBuffer();
    void SetupViewport();
    void CreateConstantBuffers();
    void CreateNullCamera();
    void CreateDefaultRasterizerState();
    void CreateDefaultBlendState();

    void* MapGenericBuffer(class DX11Buffer* buffer);
    void UnmapGenericBuffer(class DX11Buffer* buffer);

    static Device* sm_device;

    unsigned int m_width;
    unsigned int m_height;

    struct IDXGISwapChain* m_swapChain;
    struct ID3D11Device* m_device;
    struct ID3D11DeviceContext* m_immediateContext;

    struct ID3DUserDefinedAnnotation* m_annotation;

    struct ID3D11Texture2D* m_depthBuffer;
    DepthStencilState* m_depthStencilState;
    struct ID3D11DepthStencilView* m_depthStencilView;

    struct ID3D11RenderTargetView* m_backBuffer; // TODO: add 'view'

    RasteriserState* m_defaultRasterizerState;

    struct PerFrameVertexConstantBuffer
    {
    };

    // see cbPerObject in SimpleVertex.hlsl
    struct PerObjectVertexConstantBuffer
    {
        DirectX::XMMATRIX   m_worldViewProjection; // was XMFLOAT4X4
        DirectX::XMMATRIX   m_world;
        DirectX::XMMATRIX   m_worldView;
        DirectX::XMVECTOR   m_oneOverHeightMapSize;
    };

    struct PerFramePixelConstantBuffer
    {
        DirectX::XMFLOAT3   m_lightDir;
        float               m_ambient;
    };

    struct PerObjectPixelConstantBuffer
    {
        DirectX::XMFLOAT4   m_matAmbientColour;
        DirectX::XMFLOAT4   m_matDiffuseColour; // tbh, weird to have this in the pixel shader. this is just per the stolen original
        DirectX::XMFLOAT4   m_matSpecularColourShininess; // .rgb = colour, .a = shininess
        DirectX::XMVECTOR   m_eyeWorldPos;
        DirectX::XMMATRIX   m_view;
        DirectX::XMMATRIX   m_invView;
        float               m_reflectivity;
    };

    class ConstantBuffer* m_perFrameVertexConstantBuffer;
    class ConstantBuffer* m_perObjectVertexConstantBuffer;
    class ConstantBuffer* m_perFramePixelConstantBuffer;
    class ConstantBuffer* m_perObjectPixelConstantBuffer;

    Camera* GetCamera() { return m_activeCamera ? m_activeCamera : m_nullCamera; }
    Camera* m_nullCamera;
    Camera* m_activeCamera;
    DirectX::XMMATRIX m_worldMatrix;

    class MaterialManager* m_materialManager;
    class TextureManager* m_textureManager;

    BlendState* m_defaultBlendState;
    std::vector<BlendState*> m_blendStateStack;

    RasteriserState* m_defaultRasteriserState;
    std::vector<RasteriserState*> m_rasteriserStateStack;

    DepthStencilState* m_defaultDepthStencilState;
    std::vector<DepthStencilState*> m_depthStencilStateStack;
};

class DebugEvent
{
public:
    DebugEvent(class Device* device, const char* text)
        : m_device(device)
    {
        m_device->PushDebugEvent(text);
    }
    ~DebugEvent()
    {
        m_device->PopDebugEvent();
    }
private:
    Device* m_device;
};
