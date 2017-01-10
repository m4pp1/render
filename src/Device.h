#pragma once
#include <DirectXMath.h>

#define DEFERRED_LIGHTING
//#define DEFERRED_LIGHTING_DEBUG_POS_BUFFER

#ifdef DEFERRED_LIGHTING
    #define ANTI_ALIAS
#endif

#include "DebugUtil/ResourceName.h"
#include "Light/LightingConfig.h"
#include "Light/Light.h"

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
struct Light;
class BlendState;
class BlendStateSetup;
class RasteriserState;
class RasteriserStateSetup;
class DepthStencilState;
class DepthStencilStateSetup;
class UnitSphere;

class Device
{
public:
    friend class DX11Texture;

    static const unsigned int MaxInfluencesPerBone = 4;
    static const unsigned int MaxBonesPerMesh = 64;

    Device(HWND hWnd, const unsigned int width, const unsigned int height, const LightingConfig& lightingConfig);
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

    enum VertexConstantBufferID
    {
        VertexConstantBufferID_PerFrame,            // 0
        VertexConstantBufferID_PerObjectGeneric,    // 1
        VertexConstantBufferID_PerObjectMaterial,   // 2
        VertexConstantBufferID_PerObjectBones,      // 3
    };

    enum PixelConstantBufferID
    {
        PixelConstantBufferID_PerFrame,             // 0
        PixelConstantBufferID_PerObjectGeneric,     // 1
        PixelConstantBufferID_PerObjectMaterial,    // 2
        PixelConstantBufferID_Lighting,             // 3
    };

    const unsigned int GetWidth() const { return m_width; }
    const unsigned int GetHeight() const { return m_height; }
    float GetAspect() const { return (float)m_width / (float)m_height; }

    VertexLayout* CreateLayout(const VertexLayoutSetup& setup, ShaderCode* vertexShaderCode);
    VertexBuffer* CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, VertexLayout* layout, const bool isDynamic);
    IndexBuffer* CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num);
    ConstantBuffer* CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic);

    ShaderCode* Compile(const ShaderCodeSetup& setup, LightingConfig* overrideLightingConfig = NULL, bool assertOnError = true);
    VertexShader* CreateVertexShader(ShaderCode* shaderCode, bool assertOnError = true);
    PixelShader* CreatePixelShader(ShaderCode* shaderCode, bool assertOnError = true);

    Texture* CreateTexture(const std::string& filename, const bool isCubeMap);
    TextureSampler* CreateTextureSampler(const TextureSamplerSetup& samplerSetup);
    Texture* CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height);
    Texture* CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height);
    Material* CreateMaterial(const MaterialSetup& setup);

    BlendState* CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup);
    RasteriserState* CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup);
    DepthStencilState* CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup);

    void RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef);

    void* Map(VertexBuffer* vertexBuffer);
    void Unmap(VertexBuffer* vertexBuffer);

    void* Map(ConstantBuffer* constantBuffer);
    void Unmap(ConstantBuffer* constantBuffer);

    void BeginFrame();

    void Clear();

    void SetCamera(Camera* camera);

    // these two functions work will use the current camera to set per frame data
    // so must be called at least per frame (TODO: rename them somehow? eg. For/FromCurrentCamera)
    void SetPerFrameConstants();
    void SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light** lights, const size_t numLights);
    void SetDeferredLights(const Light* lights, const size_t numLights); // confusing this is Light* while other is Light** ?

    void SetPerObjectConstants(const DirectX::XMMATRIX& objectWorldMatrix);

    void SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil);
    inline void SetRenderTarget(Texture* renderTarget, Texture* depthStencil) { SetRenderTargets(&renderTarget, 1, depthStencil); }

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

    void PushDepthStencilState(DepthStencilState* state, unsigned int stencilRef);
    void PopDepthStencilState();

    void PushDebugEvent(const char* text);
    void PopDebugEvent();

    void Draw(UINT vertexCount, UINT startVertexLocation);
    void DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation);

    void DrawUnitSphere(const DirectX::XMMATRIX matrix);

    // only really necessary for DEFERRED_LIGHTING. 
    // indicates the main gbuffer pass is completed, it should apply lighting
    // then set the default targets ready for transparent / debug opaque rendering.
    void ApplyDeferredLighting();

    void Present();

protected:
    struct ID3D11ShaderResourceView* LoadTexture(LPCTSTR srcFile);
    void PopulateDesc(struct ID3D11ShaderResourceView* view, struct D3D11_TEXTURE2D_DESC& desc);
    
private:
    void CreateSwapChain(HWND hWnd);
    void CreateEventMarkerInterface();
    void CreateDefaultDepthBuffer();
    void CreateBackBuffer();
    void SetDefaultTargets();
    void SetupViewport();
    void CreateConstantBuffers();
    void CreateNullCamera();
    void CreateDefaultRasterizerState();
    void CreateDefaultBlendState();

    void* MapGenericBuffer(class DX11Buffer* buffer);
    void UnmapGenericBuffer(class DX11Buffer* buffer);

    void InternalSetRenderTargets(UINT numViews, struct ID3D11RenderTargetView *const *ppRenderTargetViews, struct ID3D11DepthStencilView *pDepthStencilView);
    void InternalSetLights(const DirectX::XMFLOAT3& ambient, const Light** lights, const size_t numLights, const LightingConfig& lightingConfig, const bool setScissorRect);
    void SetDefaultScissor();
    RECT CalcScissorRect(const DirectX::XMFLOAT3 & posVS, float radius); // doesn't like return of D3D11_RECT
    Texture* InternalCreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const enum DXGI_FORMAT format);

    static Device* sm_device;

    unsigned int m_width;
    unsigned int m_height;
    LightingConfig m_lightingConfig;

    struct IDXGISwapChain* m_swapChain;
    struct ID3D11Device* m_device;
    struct ID3D11DeviceContext* m_immediateContext;

    struct ID3DUserDefinedAnnotation* m_annotation;

    class DX11DepthStencilTexture* m_depthStencilTexture;
    DepthStencilState* m_depthStencilState;
    DepthStencilState* m_debugDepthStencilState;

    // retained for Clear(), though likely can expand use for debugging
    struct CurrentRenderTargets
    {
        static const int MaxTargets = 4;

        struct ID3D11RenderTargetView* m_rtView[MaxTargets];
        unsigned int m_numTargets;

        struct ID3D11DepthStencilView* m_depthStencilView;
    } m_currentRenderTargets;

    struct ID3D11RenderTargetView* m_backBuffer; // TODO: add 'view'

    RasteriserState* m_defaultRasterizerState;

    // see cbPerFrame in SimpleVertex.hlsl
    struct PerFrameVertexConstantBuffer
    {
    };

    // see cbPerFrame in SimplePixel.hlsl
    struct PerFramePixelConstantBuffer
    {
        DirectX::XMMATRIX   m_invView;
    };

    // see cbPerObjectGeneric in SimpleVertex.hlsl
    struct PerObjectVertexConstantBuffer
    {
        DirectX::XMMATRIX   m_worldViewProjection; // was XMFLOAT4X4
        DirectX::XMMATRIX   m_world;
        DirectX::XMMATRIX   m_worldView;
    };

    // see cbPerObjectGeneric in SimplePixel.hlsl
    struct PerObjectPixelConstantBuffer
    {
    };

    // see cbLighting in Lighting.hlsh (used by both forward and deferred rendering)
    // frequency (eg. per object, per frame) you set this is up to caller
    struct LightData
    {
        DirectX::XMFLOAT3   m_lightPosDir;
        float               m_lightInvRadiusSquare;

        DirectX::XMFLOAT3   m_lightColour;
        float               m_padding;
    };

    static const unsigned int MaxLights = 4;
    struct LightingPixelConstantBuffer
    {
        DirectX::XMFLOAT3   m_ambient;
        float               m_padding1;
        LightData           m_lights[MaxLights];
    };

    class ConstantBuffer*   m_perFrameVertexConstantBuffer;
    class ConstantBuffer*   m_perObjectVertexConstantBuffer;
    class ConstantBuffer*   m_perFramePixelConstantBuffer;
    class ConstantBuffer*   m_perObjectPixelConstantBuffer;
    class ConstantBuffer*   m_lightingPixelConstantBuffer;

    struct FullScreenQuadVertex
    {
        static const unsigned int Num = 4;

        DirectX::XMFLOAT2   m_position;
        DirectX::XMFLOAT2   m_texCoord;
    };

    static FullScreenQuadVertex s_fullScreenQuadVertexBuffer[FullScreenQuadVertex::Num];

#ifdef DEFERRED_LIGHTING
    // see cbPerFrame in DeferredLightingVertex.hlsl
    struct DeferredLightingVertexConstantBuffer
    {
        DirectX::XMMATRIX   m_matInvProjection;
    };

    // see cbPerFrame in DeferredLightingPixel.hlsl
    struct DeferredLightingPixelConstantBuffer
    {
        DirectX::XMFLOAT2   m_depthPlanes;
        float               m_viewZ;
        DirectX::XMMATRIX   m_matInvProjection;
    };

    // see cbPerFrame inClearPixelShader.hlsl
    struct ClearPixelConstantBuffer
    {
        DirectX::XMVECTOR   m_clearColour;
    };

    void CreateDeferredResources();
    void DestroyDeferredResources();

    void SetPerFrameDeferredConstants(Camera* camera);
    void SetupMainPass();
    void ApplyLighting();

    void ClearShaderResources();

    // bundle all the deferred member together for clarity
    struct DeferredData
    {

        class DX11RenderTargetTexture* m_targetDiffuse;
        class DX11RenderTargetTexture* m_targetSpecular;
        class DX11RenderTargetTexture* m_targetNormal;
        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        class DX11RenderTargetTexture* m_targetPosition1;
        class DX11RenderTargetTexture* m_targetPosition2;
        #endif

        TextureSampler* m_textureSampler;

        class ConstantBuffer* m_lightingVertexConstantBuffer;
        class ConstantBuffer* m_lightingPixelConstantBuffer;
        Camera* m_lightingCamera;

        enum LightingPixelShaders
        {
            LightingPixelShader_Global,
            LightingPixelShader_SingleDirectional,
            LightingPixelShader_SinglePoint,

            num_LightingPixelShader
        };

        VertexShader* m_lightingVertexShader;
        PixelShader* m_lightingPixelShader[num_LightingPixelShader];
        VertexBuffer* m_lightingVertexBuffer;

        LightingConfig m_pixelShaderLightingConfig[num_LightingPixelShader];

        PixelShader* m_clearPixelShader;
        class ConstantBuffer* m_clearPixelConstantBuffer;

        DepthStencilState* m_mainSceneDepthStencilState;
        DepthStencilState* m_backgroundClearDepthStencilState;

        BlendState* m_additiveBlend;

        static const size_t MaxDeferredLights = 256;
        Light m_deferredLights[MaxDeferredLights];
        size_t m_numDeferredLights;

    } m_deferred;
#endif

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

    UnitSphere* m_noGBufferUnitSphere;

    ID3D11RenderTargetView* m_defaultTargetView;

    #ifdef ANTI_ALIAS
    void CreateAntiAliasResources();
    void DestroyAntiAliasResources();
    void ApplyAntiAliasToBackBuffer();

    struct AntiAliasConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    class DX11RenderTargetTexture* m_targetLighting;
    VertexShader* m_antiAliasVertexShader;
    PixelShader* m_antiAliasPixelShader;
    VertexBuffer* m_antiAliasVertexBuffer;
    ConstantBuffer* m_antiAliasConstantBuffer;
    bool m_antiAliasEnabled;
    #endif
};

class ScopedDebugEvent
{
public:
    ScopedDebugEvent(class Device* device, const char* text);
    ~ScopedDebugEvent();
private:
    Device* m_device;
};
