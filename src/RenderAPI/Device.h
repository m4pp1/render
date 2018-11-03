#pragma once
#include <DirectXMath.h>

#ifdef VULKAN
#include "RenderAPI/Vulkan/Device_VulkanIncludes.h"
#endif

#include "RenderAPI/Core/Debug/ResourceName.h"
#include "RenderAPI/Core/Light/LightingConfig.h"
#include "RenderAPI/Core/Light/Light.h"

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
struct TextureSetup;
class Material;
struct MaterialSetup;
struct Light;
class BlendState;
class BlendStateSetup;
class RasteriserState;
class RasteriserStateSetup;
class DepthStencilState;
class DepthStencilStateSetup;
class PipelineState;
class UnitSphere;
class DeferredLighting;
class FullScreenEffect;
class PostProcessStack;
class ToneMap;
class GodRays;
class PostProcess;
enum SceneRenderPass;

struct ObjectRenderData
{
    ObjectRenderData(const DirectX::XMMATRIX& matrix, float opacity = 1.0f)
        : m_worldMatrix(matrix)
        , m_opacity(1.0f)
    {
    }

    ObjectRenderData()
        : m_worldMatrix(DirectX::XMMatrixIdentity())
        , m_opacity(1.0f)
    {
    }

    DirectX::XMMATRIX   m_worldMatrix;
    float               m_opacity;            // TBH probably promote opacity to ObjectColour
};

class Device
{
public:
    friend class DX11Texture;
    friend class DX11PipelineState;

    static const unsigned int MaxInfluencesPerBone = 4;
    static const unsigned int MaxBonesPerMesh = 64;
    static const unsigned int MaxRenderTargets = 8;

    Device(HWND hWnd, const unsigned int width, const unsigned int height, const LightingConfig& lightingConfig);
    ~Device();

    static float s_clearColour[4];
    static Device* Get() { assert(sm_device); return sm_device; } // bit on the fence whether this is good or not, but we do need it in some weird places (eg. texture loading)
    const LightingConfig& GetLightingConfig() const { return m_lightingConfig; }
    void HACK_SetToneMapLumContrib(float value);
    void HACK_EnableGodRays(bool value);
    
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
        VertexConstantBufferID_PostProcess,         // 4
        VertexConstantBufferID_Reflection,          // 5
    };

    enum PixelConstantBufferID
    {
        PixelConstantBufferID_PerFrame,             // 0
        PixelConstantBufferID_PerObjectGeneric,     // 1
        PixelConstantBufferID_PerObjectMaterial,    // 2
        PixelConstantBufferID_Lighting,             // 3
        PixelConstantBufferID_PostProcess,          // 4
        PixelConstantBufferID_Reflection,           // 5
    };

    enum FullScreenShader
    {
        FullScreenShader_Copy,
        FullScreenShader_CopyRRR,
        FullScreenShader_LineariseDepth,

        num_FullScreenShader
    };

    enum RenderTargetFormat
    {
        RenderTargetFormat_BackBufferCompatible,
        RenderTargetFormat_ARGB_Float,
        RenderTargetFormat_ARGB_U8,
        RenderTargetFormat_ARGB_U8_Linear,
        RenderTargetFormat_R_Float,
        RenderTargetFormat_R_U8_Linear,

        num_RenderTargetFormat
    };

    struct ViewVars
    {
        bool m_isClippingPass;
        DeferredLighting* m_deferredLighting;
        Texture* m_renderTargetTexture;
        Texture* m_depthStencilTexture;
    };

    static const float s_specPowerRangeMin;
    static const float s_specPowerRangeMax;

    const unsigned int GetWidth() const { return m_width; }
    const unsigned int GetHeight() const { return m_height; }
    float GetAspect() const { return (float)m_width / (float)m_height; }

    VertexLayout* CreateLayout(const VertexLayoutSetup& setup, ShaderCode* vertexShaderCode);
    VertexBuffer* CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, VertexLayout* layout, const bool isDynamic);
    IndexBuffer* CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num);
    ConstantBuffer* CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic);

    template<typename T>
    class ConstantBufferMapHelper
    {
    public:
        ConstantBufferMapHelper(Device* device, ConstantBuffer* cb) : m_device(device), m_constantBuffer(cb) { m_data = (T*)m_device->Map(cb); }
        ~ConstantBufferMapHelper() { m_device->Unmap(m_constantBuffer); }

        T* GetData() { return m_data; }
    private:
        Device* m_device;
        ConstantBuffer* m_constantBuffer;
        T* m_data;
    };

    ShaderCode* Compile(const ShaderCodeSetup& setup, LightingConfig* overrideLightingConfig = NULL, bool assertOnError = true);
    VertexShader* CreateVertexShader(ShaderCode* shaderCode, bool assertOnError = true);
    PixelShader* CreatePixelShader(ShaderCode* shaderCode, bool assertOnError = true);

    static const int LoadResult_IsX2Bias = 0x01;
    Texture* CreateTexture(const TextureSetup& setup, int* loadResult); // favour using TextureManager::Load()
    TextureSampler* CreateTextureSampler(const TextureSamplerSetup& samplerSetup);
    Texture* CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, RenderTargetFormat format);
    Texture* CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height);
    Material* CreateMaterial(const MaterialSetup& setup);

    BlendState* CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup);
    RasteriserState* CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup);
    DepthStencilState* CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup);

	// TODO: material setup, multisample setup
	PipelineState* CreatePipelineState(
        const ResourceName& resourceName,
		const ShaderCode* vertexCode,
		const ShaderCode* fragmentCode,
		const LightingConfig* overrideLightingConfig,
		const VertexLayout* vertexLayout,
		const Topology topology,
		const RasteriserStateSetup& rasterization,
		const DepthStencilStateSetup& depthStencil,
		const BlendStateSetup& blend);

	void RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef, LightingConfig* overrideLightingConfig = NULL);

    void* Map(VertexBuffer* vertexBuffer);
    void Unmap(VertexBuffer* vertexBuffer);

    void* Map(ConstantBuffer* constantBuffer);
    void Unmap(ConstantBuffer* constantBuffer);

    Texture* CreateStagingTextureToRead(Texture* srcTexture); // to read from an existing texture, use this, then CopyTexture from original to this, then Map() for read
    void* Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch = NULL, UINT* depthPitch = NULL);
    void Unmap(Texture* texture, UINT lod);

	void AddPostProcess(PostProcess* postProcess, const int postProcessFlags, const int forcedIndex = -1); // only for use during setup
	void RemovePostProcess(PostProcess* postProcess);
    Texture* GetDepthStencilTexture() const; // please don't let this leak everywhere :(
    Texture* GetDeferredNormalsTexture() const;
    Texture* GetTransparentPassTarget(); // could be const? needs EffectStack::GetHead() to be const
    DirectX::XMMATRIX BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera);

	void BeginFrame();
    void BeginView(ViewVars* customViewVars = NULL);

    void SetCamera(Camera* camera);
    Camera* GetCamera() { return m_activeCamera ? m_activeCamera : m_nullCamera; }

    void ClearRenderTarget(Texture* texture, float* clearColour4); // NULL clearColour4 = clear to clear colour
    void ClearCurrentDepthStencil();

    // these two functions work will use the current camera to set per frame data
    // so must be called at least per frame (TODO: rename them somehow? eg. For/FromCurrentCamera)
    void SetPerViewConstants();
    void SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig = NULL, const bool setScissorRect = false);
    void SetDeferredLights(const Light* lights, const size_t numLights); // confusing this is Light* while other is Light** ?

    // accessors for DeferredLighting: it keeps its own lighting constant buffer (with its own lights), then restores the original for the transparent pass
    size_t GetLightingPixelConstantBufferSize() const { return sizeof(LightingPixelConstantBuffer); }
    void RestoreGlobalLightingConstantBuffer();

    void SetObjectRenderData(const ObjectRenderData& renderData); 

    // if your shader uses depthStencil as a texture source (ie. a 'ShaderResource'), you need to set readOnlyDepthStencil or dx will NULL the input texture
    void SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil, const bool readOnlyDepthStencil = false);

    void SetDefaultScissor();

	void SetPipelineState(PipelineState* pipelineState); // ensure you set pipeline *before* VertexBuffer

	void SetVertexBuffer(VertexBuffer* vertexBuffer);
    void SetIndexBuffer(IndexBuffer* indexBuffer);

	/*LEGACY:*/ void SetVertexConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer);
	/*LEGACY:*/ void SetPixelConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer);
	/*LEGACY:*/ void SetVertexShader(VertexShader* shader);
	/*LEGACY:*/ void SetPixelShader(PixelShader* shader);
	/*LEGACY:*/ void SetTopology(Topology topology);

	/*LEGACY:*/ void ClearShaderResources();
    /*LEGACY:*/ void SetVertexShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler);
    /*LEGACY:*/ void SetPixelShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler);

	void SetMaterial(Material* material);

    /*LEGACY:*/ void PushBlendState(BlendState* state);
    /*LEGACY:*/ void PopBlendState();

    /*LEGACY:*/ void PushRasteriserState(RasteriserState* state);
    /*LEGACY:*/ void PopRasteriserState();

    /*LEGACY:*/ void PushDepthStencilState(DepthStencilState* state, unsigned int stencilRef);
    /*LEGACY:*/ void PopDepthStencilState();

    void PushDebugEvent(const char* text);
    void PopDebugEvent();

    void BeginScenePass(const SceneRenderPass sceneRenderPass);
    void EndScenePass();
    bool IsScenePassWireframe();

    bool IsClippingPass() const { return m_frameViewVars->m_isClippingPass; }

    void Draw(UINT vertexCount, UINT startVertexLocation);
    void DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation);

    void RenderFullScreenShader(FullScreenShader fullScreenShader);
    void DrawUnitSphere(const DirectX::XMMATRIX matrix);

    void CopyTexture(Texture* src, Texture* dst);

    // only really necessary for DEFERRED_LIGHTING. 
    // indicates the main gbuffer pass is completed, it should apply lighting
    // then set the default targets ready for transparent / debug opaque rendering.
    void ApplyDeferredLighting();

	void EndView(); // tbh, slightly unsure of the sequencing of this relative to ApplyDeferredLighting()

    void Present(bool isQuitting);

    void SetSunPosition(const DirectX::XMFLOAT3& sunPosition, float radius);
    void RebuildAllShaders();

public:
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
    struct MultiLightData
    {
        DirectX::XMFLOAT2   m_depthPlanes;
        DirectX::XMFLOAT2   m_specPowerRange;

        DirectX::XMFLOAT3   m_ambient;
        float               m_padding1;

        LightData           m_lights[MaxLights];
    };

protected:
#ifdef VULKAN
#else
	struct LoadTextureResult
    {
        LoadTextureResult() : resultFlags(0) {}

        struct ID3D11Resource*              resource;
        struct ID3D11ShaderResourceView*    view;
        int                                 resultFlags;
    };

	void CreateLoadTextureResult(LPCTSTR srcFile, struct D3D11_TEXTURE2D_DESC& baseImage, std::vector<struct D3D11_SUBRESOURCE_DATA>& subArray, bool generateMips, Device::LoadTextureResult& result);
    LoadTextureResult LoadTexture(LPCTSTR srcFile, const bool forceLinear, const bool forceWICLoader, const bool stripPath);
    void PopulateDesc(struct ID3D11Resource* resource, struct D3D11_TEXTURE2D_DESC& desc);
#endif
    
private:
	void InitCommon();
	void DoneCommon();

#ifdef VULKAN
	void CreateNullCamera();
#else
	void CreateSwapChain(HWND hWnd);
	void CreateEventMarkerInterface();
	void CreateDefaultDepthBuffer();
	void CreateBackBuffer();
	void SetupViewport();
	void CreateConstantBuffers();
	void CreateNullCamera();
	void CreateDefaultRasterizerState();
	void CreateDefaultBlendState();
#endif
    void CreateNullTextureAndSampler();

    void CreateFullScreenShaders();
    void DestroyFullScreenShaders();

#ifdef VULKAN
#else
	void* MapGenericBuffer(class DX11Buffer* buffer);
    void UnmapGenericBuffer(class DX11Buffer* buffer);
    void* InternalMap(struct ID3D11Resource* resource, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch);

    void InternalSetRenderTargets(UINT numViews, struct ID3D11RenderTargetView *const *ppRenderTargetViews, struct ID3D11DepthStencilView *pDepthStencilView);
    void InternalSetViewport(const struct D3D11_VIEWPORT& viewport);
    RECT CalcScissorRect(const DirectX::XMFLOAT3 & posVS, float radius); // doesn't like return of D3D11_RECT
    Texture* InternalCreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, enum DXGI_FORMAT format, struct ID3D11Texture2D* existingTexture = NULL, bool existingIsBackBuffer = false);
    void DebugRenderLight(const Light& light, Camera* camera);
#endif

private:
    static Device* sm_device;

    unsigned int m_width;
    unsigned int m_height;
    RECT m_viewportRect;
    LightingConfig m_lightingConfig;

#ifdef VULKAN
#else
    struct IDXGISwapChain* m_swapChain;
    struct ID3D11Device* m_device;
    struct ID3D11DeviceContext* m_immediateContext;

    struct ID3DUserDefinedAnnotation* m_annotation;
#endif
	std::vector<std::string> m_debugMarkers;

#ifdef VULKAN
#else
	class DX11DepthStencilTexture* m_mainDepthStencilTexture;
#endif
    DepthStencilState* m_depthStencilState;
    DepthStencilState* m_debugDepthStencilState;

    // retained for Clear(), though likely can expand use for debugging
    struct CurrentRenderTargets
    {
        struct ID3D11RenderTargetView* m_rtView[MaxRenderTargets];
        unsigned int m_numTargets;

        struct ID3D11DepthStencilView* m_depthStencilView;
    } m_currentRenderTargets;

    class DX11RenderTargetTexture* m_backBuffer;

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
        float               m_opacity;
    };

    typedef MultiLightData LightingPixelConstantBuffer;

    FullScreenEffect* m_fullScreenShader[num_FullScreenShader];

    class ConstantBuffer*   m_perFrameVertexConstantBuffer;
    class ConstantBuffer*   m_perObjectVertexConstantBuffer;
    class ConstantBuffer*   m_perFramePixelConstantBuffer;
    class ConstantBuffer*   m_perObjectPixelConstantBuffer;
    class ConstantBuffer*   m_lightingPixelConstantBuffer;

    Camera* m_nullCamera;
    Camera* m_activeCamera;
    DirectX::XMMATRIX m_worldMatrix;

    class MaterialManager* m_materialManager;
    class TextureManager* m_textureManager;

    BlendState* m_defaultBlendState;
    std::vector<BlendState*> m_blendStateStack;

    RasteriserState* m_defaultRasteriserState;
    RasteriserState* m_wireframeRasteriserState;
    std::vector<RasteriserState*> m_rasteriserStateStack;

    DepthStencilState* m_defaultDepthStencilState;
    struct DepthStencilStateAndStencilRef
    {
        DepthStencilState*  m_state;
        UINT                m_stencilRef;
    };
    std::vector<DepthStencilStateAndStencilRef> m_depthStencilStateStack;

    UnitSphere* m_noGBufferUnitSphere;

    PostProcessStack* m_effectStack;
    DeferredLighting* m_mainDeferredLighting;
    ToneMap* m_toneMap;
    GodRays* m_godRays;

    Texture* m_nullTexture;
    TextureSampler* m_nullSampler;

    ViewVars m_defaultViewVars;
    ViewVars* m_frameViewVars;

    bool m_debugWireframe;

#ifdef VULKAN
#include "RenderAPI/Vulkan/Device_VulkanPrivate.h"
#endif

private:
    // clunky declaration after PerObjectVertexConstantBuffer has been defined
    void BuildPerObjectVertexConstantBuffer(PerObjectVertexConstantBuffer* cb, const DirectX::XMMATRIX& worldMatrix, Camera* camera);
};

class ScopedDebugEvent
{
public:
    ScopedDebugEvent(class Device* device, const char* text);
    ~ScopedDebugEvent();
private:
    Device* m_device;
};
