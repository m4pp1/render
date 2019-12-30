#pragma once
#include <DirectXMath.h>

#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Core/Light/LightingConfig.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Base/Texture/TextureLayout.h" // TODO: migrate to c++11 enum forwarding
#include "RenderAPI/Base/Shader/ShaderType.h"
#include "RenderAPI/DeviceTypes.h"

class VertexLayout;
class VertexLayoutSetup;
class VertexBuffer;
class IndexBuffer;
class ConstantBuffer;
class StructuredBuffer;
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
class PipelineStateSetup;
class PipelineState;
struct PipelineStateVariant;
class UnitSphere;
class DeferredLighting;
class FullScreenEffect;
class PostProcessStack;
class ToneMap;
class GodRays;
class PostProcess;
struct RenderPassSetup;
class RenderPass;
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
    friend struct Vulkan;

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
    
    void RegisterAttachable(DeviceAttachable* attachable) { m_attachables.push_back(attachable); }
    void RegisterInitable(DeviceInitable* initable);
    void UnregisterInitable(DeviceInitable* initable);

    enum VertexConstantBufferID
    {
        VertexConstantBufferID_PerFrame,            // 0
        VertexConstantBufferID_PerObjectGeneric,    // 1
        VertexConstantBufferID_PerObjectMaterial,   // 2
        VertexConstantBufferID_PerObjectBones,      // 3
        VertexConstantBufferID_PostProcess,         // 4
        //VertexConstantBufferID_Reflection,          // 5
    };

    enum PixelConstantBufferID
    {
        PixelConstantBufferID_PerFrame,             // 0
        PixelConstantBufferID_PerObjectGeneric,     // 1
        PixelConstantBufferID_PerObjectMaterial,    // 2
        PixelConstantBufferID_Lighting,             // 3
        PixelConstantBufferID_PostProcess,          // 4
        //PixelConstantBufferID_Reflection,           // 5
    };

    enum GlobalBufferType
    {
        GlobalBufferType_BoneMatrices,
    };

    enum FullScreenShader
    {
        FullScreenShader_Copy,
        FullScreenShader_CopyRRR,
        FullScreenShader_LineariseDepth,

        num_FullScreenShader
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
    StructuredBuffer* CreateStructuredBuffer(const ResourceName& debugName, const void* data, const GlobalBufferType bufferType, const UINT structSize, const UINT num, const bool isDynamic);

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

    Texture* CreateTexture(const TextureSetup& setup); // favour using TextureManager::Load()
    TextureSampler* CreateTextureSampler(const TextureSamplerSetup& samplerSetup, const size_t mipLevels);
    Texture* CreateBackBufferRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height); // there shall be only one
    Texture* CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, DeviceRenderTargetFormat format);
    Texture* CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height);
    Material* CreateMaterial(PipelineState* pipeline, const MaterialSetup& setup);

    BlendState* CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup);
    RasteriserState* CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup);
    DepthStencilState* CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup);

    // TODO: material setup, multisample setup
    PipelineState* CreatePipelineState(const ResourceName& resourceName, const PipelineStateSetup& setup);

    void RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef, LightingConfig* overrideLightingConfig = NULL);

    void* Map(VertexBuffer* vertexBuffer);
    void Unmap(VertexBuffer* vertexBuffer);

    void* Map(ConstantBuffer* constantBuffer);
    void Unmap(ConstantBuffer* constantBuffer);

    void* Map(StructuredBuffer* structuredBuffer);
    void Unmap(StructuredBuffer* structuredBuffer);

    const size_t GetMaterialUnformBufferHandle(Material* material, ShaderType shaderType, const char* name) const;
    void* MapMaterialUniformBuffer(Material* material, ShaderType shaderType, const size_t id);
    void UnmapMaterialUniformBuffer(Material* material, ShaderType shaderType, const size_t id);

    const size_t GetMaterialStorageBufferHandle(Material* material, ShaderType shaderType, const char* name) const;
    void* MapMaterialStorageBuffer(Material* material, ShaderType shaderType, const size_t id);
    void UnmapMaterialStorageBuffer(Material* material, ShaderType shaderType, const size_t id);

    Texture* CreateStagingTextureToRead(Texture* srcTexture); // to read from an existing texture, use this, then CopyTexture from original to this, then Map() for read
    Texture* CreateStagingTextureToWrite(Texture* dstTexture); // to write to an existing texture, use this, Map() for write, then CopyTexture from this to original
    void* Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch = NULL, UINT* depthPitch = NULL);
    void Unmap(Texture* texture, UINT lod);

    RenderPass* CreateRenderPass(const ResourceName& resourceName, const RenderPassSetup& renderPassSetup);
    void BeginPass(RenderPass* renderPass);
    void EndPass(RenderPass* renderPass);

    void Attach();
    void Detach();

    /*LEGACY:*/ void AddPostProcess(PostProcess* postProcess, const int postProcessFlags, const int forcedIndex = -1); // only for use during setup
    /*LEGACY:*/ void RemovePostProcess(PostProcess* postProcess);
    /*LEGACY:*/ Texture* GetDepthStencilTexture() const; // please don't let this leak everywhere :(
    /*LEGACY:*/ Texture* GetDeferredNormalsTexture() const;
    /*LEGACY:*/ Texture* GetTransparentPassTarget(); // could be const? needs EffectStack::GetHead() to be const
    DirectX::XMMATRIX BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera);

    void BeginFrame();
    void BeginView();

    void SetCamera(Camera* camera);
    Camera* GetCamera() { return m_activeCamera ? m_activeCamera : m_nullCamera; }

    void GetViewportRect(ScissorRect& viewportRect) const;

    void ClearRenderTarget(Texture* texture, float* clearColour4); // NULL clearColour4 = clear to clear colour
    void ClearCurrentDepthStencil();

    // these two functions work will use the current camera to set per frame data
    // so must be called at least per frame (TODO: rename them somehow? eg. For/FromCurrentCamera)
    void SetPerViewConstants();
    void SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig = NULL, const bool setScissorRect = false);
    void SetDeferredLights(const Light* lights, const size_t numLights); // confusing this is Light* while other is Light** ?

    // accessors for DeferredLighting: it keeps its own lighting constant buffer (with its own lights), then restores the original for the transparent pass
    size_t GetLightingPixelConstantBufferSize() const { /*return sizeof(LightingPixelConstantBuffer);*/assert(false); return 0; }
    void RestoreGlobalLightingConstantBuffer();

    // vulkan fudge
    void TransitionTextureLayout(Texture* texture, TextureLayout oldLayout, TextureLayout newLayout);

    void SetObjectRenderData(const ObjectRenderData& renderData); 

    // if your shader uses depthStencil as a texture source (ie. a 'ShaderResource'), you need to set readOnlyDepthStencil or dx will NULL the input texture
    void SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil, const bool readOnlyDepthStencil = false);

    void SetDefaultScissor();

    void PushPipelineStateVariant(const PipelineStateVariant& variant); // likely this is done per-scene, that's the frequency i expect these variables to change at. could become a stack of overrides.
    void PopPipelineStateVariant();
    void SetPipelineState(PipelineState* pipelineState); // ensure you set pipeline *before* VertexBuffer

    // this is a bit of a hack currently
    // - a GlobalStructuredBuffer is tied to a Material. 
    // - we don't specify if the buffer is for vp or fp, that's dealt with internally
    // - TODO: strictly, the slot is redundant as we had to create with it
    void SetGlobalBuffer(const GlobalBufferType bufferType, StructuredBuffer* structuredBuffer); 

    void SetVertexBuffer(VertexBuffer* vertexBuffer);
    void SetIndexBuffer(IndexBuffer* indexBuffer);

    /*LEGACY:*/ void SetVertexConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer);
    /*LEGACY:*/ void SetPixelConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer);
    /*LEGACY:*/ void SetVertexShader(VertexShader* shader);
    /*LEGACY:*/ void SetPixelShader(PixelShader* shader);
    /*LEGACY:*/ void SetTopology(DeviceTopology topology);

    /*LEGACY:*/ void ClearShaderResources();
    /*LEGACY:*/ void SetVertexShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler);
    /*LEGACY:*/ void SetPixelShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler);
#ifdef VULKAN
#else
    static const size_t MaxShaderSlots = 16;
    void GetGlobalShaderResources(ShaderType shaderType, struct ID3D11ShaderResourceView** srv, struct ID3D11SamplerState** sampler, const size_t maxSlots);
    void SetShaderResources(ShaderType shaderType, struct ID3D11ShaderResourceView* const* srvs, struct ID3D11SamplerState* const* samplers, const UINT num); // only needed for internal dx11 use
#endif

    void SetMaterial(Material* material);

    /*LEGACY:*/ void PushBlendState(BlendState* state);
    /*LEGACY:*/ void PopBlendState();

    /*LEGACY:*/ void PushRasteriserState(RasteriserState* state);
    /*LEGACY:*/ void PopRasteriserState();

    /*LEGACY:*/ void PushDepthStencilState(DepthStencilState* state, unsigned int stencilRef);
    /*LEGACY:*/ void PopDepthStencilState();

    void PushDebugEvent(const char* text);
    void PopDebugEvent();

    // tbh these are pretty legacy. the contained functionality doesn't (currently) work any more
    void BeginScenePass(const SceneRenderPass sceneRenderPass);
    void EndScenePass();
    bool IsScenePassWireframe();

    void Draw(UINT vertexCount, UINT startVertexLocation);
    void DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation);

    /*LEGACY:*/ void RenderFullScreenShader(FullScreenShader fullScreenShader); // Pass supercedes this
    /*LEGACY:*/ void DrawUnitSphere(const DirectX::XMMATRIX matrix);

#ifdef VULKAN
    void SetSingleLightPushConstants(const Light& srcLight, const DirectX::XMMATRIX& sphereMatrix);
#endif

#if 0
    void CopyTexture(Texture* src, Texture* dst);
    void CopyCurrentSwapIndexToStaging(Texture* src, Texture* dst, bool immediate); // TODO: this isn't good, particularly in its current use case
#else
    void CopyTexture(Texture* src, Texture* dst, const bool immediate);
#endif

    // only really necessary for DEFERRED_LIGHTING. 
    // indicates the main gbuffer pass is completed, it should apply lighting
    // then set the default targets ready for transparent / debug opaque rendering.
    void ApplyDeferredLighting();

    void EndView(); // tbh, slightly unsure of the sequencing of this relative to ApplyDeferredLighting()

    void Present(bool isQuitting);

    void RebuildAllShaders();

    size_t GetSwapChainLength() const;


private:
    void InitCommon();
    void DoneCommon();

#ifdef VULKAN
    void CreateNullCamera();
#else
    void CreateDevice();
    void PopulateSwapChainDesc(struct DXGI_SWAP_CHAIN_DESC& swapChainDesc);
    void CreateSwapChain(HWND hWnd);
    void DestroySwapChain();
    void CreateEventMarkerInterface();
    void CreateDefaultDepthBuffer();
    void DestroyDefaultDepthBuffer();
    void CreateBackBuffer();
    void DestroyBackBuffer();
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
    Texture* InternalCreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, enum DXGI_FORMAT format, struct ID3D11Texture2D* existingTexture = NULL, bool existingIsBackBuffer = false);

    bool IsWindowRectUpToDate(UINT& newWidth, UINT& newHeight);
    void RecreateSwapChain(UINT newWidth, UINT newHeight);
#endif

    // functions used by SetGlobalLights()
    typedef struct DeviceMultiLightData LightingPixelConstantBuffer;
    void SetLightingPixelConstantBuffer(const LightingPixelConstantBuffer& cbData);
    void DebugRenderLight(const Light& light, Camera* camera);
    void SetScissorRect(ScissorRect& scissorRect);

private:
    static Device* sm_device;
    std::vector<DeviceAttachable*> m_attachables;
    std::vector<DeviceInitable*> m_initables;

    unsigned int m_width;
    unsigned int m_height;
    RECT m_viewportRect;
    LightingConfig m_lightingConfig;

#ifdef VULKAN
#else
    HWND m_hWnd;
    struct IDXGISwapChain* m_swapChain;
    struct ID3D11Device* m_device;
    struct ID3D11DeviceContext* m_immediateContext;

    struct ID3DUserDefinedAnnotation* m_annotation;
#endif
    std::vector<std::string> m_debugMarkers;

#ifdef VULKAN
#else
    class DX11DepthStencilTexture* m_mainDepthStencilTexture;
    ID3D11ShaderResourceView*   m_globalSRV[num_ShaderType][MaxShaderSlots];
    ID3D11SamplerState*         m_globalSampler[num_ShaderType][MaxShaderSlots];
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

    // PerViewConstantBuffer moved to DeviceTypes.h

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

    FullScreenEffect* m_fullScreenShader[num_FullScreenShader];

    class ConstantBuffer*   m_perViewConstantBuffer;
    class ConstantBuffer*   m_perObjectVertexConstantBuffer;
    class ConstantBuffer*   m_perObjectPixelConstantBuffer;
    class ConstantBuffer*   m_lightingPixelConstantBuffer;
    class ConstantBuffer*   m_boneMatrixConstantBuffer; // SetBoneMatrices()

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

    bool m_debugWireframe;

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
