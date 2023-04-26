#pragma once
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Core/Light/LightingConfig.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Base/Shader/ShaderType.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h" // ShaderDefineVector
#include "RenderAPI/DeviceTypes.h"
#include "System/FixedString.h"

class VertexLayout;
class VertexLayoutSetup;
class VertexBuffer;
class IndexBuffer;
class ConstantBuffer;
class StructuredBuffer;
class TextureSampler;
class TextureSamplerSetup;
class ShaderCode;
struct ShaderCodeSetup;
class VertexShader;
class PixelShader;
class Camera;
class Texture;
struct TextureSetup;
class Material;
struct MaterialSetup;
struct Light;
class BlendState;
struct BlendStateSetup;
class RasteriserState;
struct RasteriserStateSetup;
class DepthStencilState;
struct DepthStencilStateSetup;
struct PipelineStateSetup;
class PipelineState;
struct PipelineStateVariant;
class UnitSphere;
struct RenderPassSetup;
class RenderPass;
enum SceneRenderPass : int;
struct ApplicationInitData;
class ResourcesWrapper;
struct ShadowAttachData;
struct IShadowCallback;

struct ObjectRenderData
{
    ObjectRenderData(const glm::matrix& matrix, float opacity = 1.0f)
        : m_worldMatrix(matrix)
        , m_opacity(1.0f)
    {
    }

    ObjectRenderData()
        : m_worldMatrix(glm::identity_matrix())
        , m_opacity(1.0f)
    {
    }

    glm::matrix         m_worldMatrix;
    float               m_opacity;            // TBH probably promote opacity to ObjectColour
};

class Device
{
public:
    friend struct Vulkan;
    friend struct DX11Globals;

    static const unsigned int MaxInfluencesPerBone = 4;
    static const unsigned int MaxBonesPerMesh = 64;
    typedef TruncatingFixedString<80> DebugMarker;

    Device(const ApplicationInitData& initData, const LightingConfig& lightingConfig, ResourcesWrapper* resourcesWrapper);
    ~Device();

    static glm::vec4 s_clearColour;
    static Device* Get() { assert(sm_device); return sm_device; } // bit on the fence whether this is good or not, but we do need it in some weird places (eg. texture loading)
    const LightingConfig& GetLightingConfig() const { return m_lightingConfig; }
    
    void RegisterAttachable(DeviceAttachable* attachable) { m_attachables.push_back(attachable); }
    void RegisterInitable(DeviceInitable* initable);
    void UnregisterInitable(DeviceInitable* initable);

    enum VertexConstantBufferID
    {
        VertexConstantBufferID_PerFrame,            // 0
        VertexConstantBufferID_PerObjectGeneric,    // 1
        VertexConstantBufferID_PerObjectMaterial,   // 2
        VertexConstantBufferID_Unused,              // 3 (unused. bones used to go here, but PostProcess/Effect remains as '4' in several shaders)
        VertexConstantBufferID_PostProcess,         // 4
        VertexConstantBufferID_GlobalBuffer=9           
    };

    enum PixelConstantBufferID
    {
        PixelConstantBufferID_PerFrame,             // 0
        PixelConstantBufferID_PerObjectGeneric,     // 1
        PixelConstantBufferID_PerObjectMaterial,    // 2
        PixelConstantBufferID_Lighting,             // 3
        PixelConstantBufferID_PostProcess,          // 4
    };

    enum GlobalBufferType
    {
        GlobalBufferType_BoneMatrices,
    };

    static const float s_specPowerRangeMin;
    static const float s_specPowerRangeMax;

    void SetDownscale(const int downscale); // may not be applied, depends on DeviceOptions.h
    const unsigned int GetDownscale() { return m_downscale; }
    const unsigned int GetUnscaledWidth() const { return m_width; }
    const unsigned int GetUnscaledHeight() const { return m_height; }
    const unsigned int GetWidth() const { return m_width / m_downscale; }
    const unsigned int GetHeight() const { return m_height / m_downscale; }
    float GetAspect() const { return (float)m_width / (float)m_height; }
    
    // TODO: replace with 'caps' abstraction
    bool SupportsWireframe() const;
    bool SupportsClipDistance() const;

    VertexBuffer* CreateVertexBuffer(const ResourceName& debugName, const void* data, const uint structSize, const uint num, const VertexLayoutSetup& layoutSetup, const bool isDynamic);
    IndexBuffer* CreateIndexBuffer(const ResourceName& debugName, const void* data, const uint num);
    StructuredBuffer* CreateStructuredBuffer(const ResourceName& debugName, const void* data, const GlobalBufferType bufferType, const uint structSize, const uint num, const bool isDynamic);

    ShaderCode* Compile(const ShaderCodeSetup& setup, const LightingConfig* overrideLightingConfig = NULL, bool assertOnError = true, bool optimise = true);

    Texture* CreateTexture(const TextureSetup& setup); // favour using TextureManager::Load()
    TextureSampler* CreateTextureSampler(const TextureSamplerSetup& samplerSetup);
    // because these textures won't be registered in TextureManager, they can use ResourceName (ie. won't have a name in release)
    Texture* CreateBackBufferRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height); // there shall be only one
    Texture* CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, DeviceRenderTargetFormat format, const unsigned int numMips = 1, const unsigned int numLayers = 1, const bool dynamic = false);
    Texture* CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int numMips = 1, const unsigned int numLayers = 1);
    Material* CreateMaterial(PipelineState* pipeline, const MaterialSetup& setup);

    // TODO: material setup, multisample setup
    PipelineState* CreatePipelineState(const ResourceName& resourceName, const PipelineStateSetup& setup);
    void DestroyPipelineState(PipelineState* pipelineState); // to make it simpler to cache these, i've made the dtor private. call this instead.

    void* Map(VertexBuffer* vertexBuffer);
    void Unmap(VertexBuffer* vertexBuffer);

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
    void* Map(Texture* texture, uint lod, bool read, bool write, uint* rowPitch = NULL, uint* depthPitch = NULL);
    void Unmap(Texture* texture, uint lod);

    RenderPass* CreateRenderPass(const ResourceName& resourceName, const RenderPassSetup& renderPassSetup);
    void BeginPass(RenderPass* renderPass);
    void EndPass(RenderPass* renderPass);

    void Attach();
    void Detach();

    glm::matrix BuildWorldViewProjectionMatrix(const glm::matrix& worldMatrix, Camera* camera);

    void BeginFrame();
    void BeginView(const bool runInitables);

    void SetCamera(Camera* camera, glm::vec3 cameraOffset = glm::vec3(0), const bool runInitables = false);
    Camera* GetCamera() { return m_cameraVars.m_activeCamera; } // tbh exposing CameraVars might be preferable. the Camera's ProjMatrix won't have jitter applied

    void Shadow_Attach(Texture* shadowTexture, const TextureSamplerSetup& samplerSetup, ShadowAttachData& outShadowAttachData);
    void Shadow_Detach(ShadowAttachData& shadowAttachData);
    void Shadow_SetCallback(IShadowCallback* shadowCallback) { m_shadowCallback = shadowCallback; } // TODO: fix naming here too?

    void SetPreRotateMatrix(const glm::matrix& matrix);
    glm::matrix GetPreRotateMatrix() const;

    void GetViewportRect(ScissorRect& viewportRect) const;

    void ClearRenderTarget(Texture* texture, const glm::vec4* clearColour4, uint layer = -1); // NULL clearColour4 = clear to clear colour

    // these two functions work will use the current camera to set per frame data
    // so must be called at least per frame (TODO: rename them somehow? eg. For/FromCurrentCamera)
    void SetGlobalLights(const glm::vec3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig = NULL, const bool setScissorRect = false);

    // vulkan fudge
    void SetObjectRenderData(const ObjectRenderData& renderData); 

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

    void SetMaterial(Material* material);

    void WriteMarker(const char* text);
    void PushDebugEvent(const char* text);
    void PopDebugEvent();
    void EnablePerDrawVertexCounting(bool enable);

    // tbh these are pretty legacy. the contained functionality doesn't (currently) work any more
    void BeginScenePass(const SceneRenderPass sceneRenderPass);
    void EndScenePass();

    void Draw(uint vertexCount, uint startVertexLocation);
    void DrawIndexed(uint vertexCount, uint startIndexLocation, uint baseVertexLocation);

    bool SupportsSingleLightPushConstants();
    void SetSingleLightPushConstants(const Light& srcLight, const glm::matrix& sphereMatrix);

#if 0
    void CopyTexture(Texture* src, Texture* dst);
    void CopyCurrentSwapIndexToStaging(Texture* src, Texture* dst, bool immediate); // TODO: this isn't good, particularly in its current use case
#else
    void CopyTexture(Texture* src, Texture* dst, const bool immediate);
#endif

    void EndView(); // tbh, slightly unsure of the sequencing of this relative to ApplyDeferredLighting()

    void Present(bool isQuitting);
    void PopulatePassTimings(PassTimingVector& passTimings) const;

    size_t GetSwapChainLength() const;


private:
    void InitCommon();
    void DoneCommon();
    ShaderCode* InternalCompile(const ShaderCodeSetup& setup, const ShaderDefineVector& engineDefines, bool assertOnError, bool optimise);
    void InternalSetCamera(Camera* camera, const PerViewConstantBuffer& cb);
    void BuildPerObjectData(const glm::matrix& worldMatrix, PerObjectVertexConstantBuffer& data);

#ifdef VULKAN
#else
    void* InternalMap(struct ID3D11Resource* resource, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch);
    Texture* InternalCreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const unsigned int depth, enum DXGI_FORMAT format, unsigned int numMips, unsigned int numLayers, struct ID3D11Texture2D* existingTexture = NULL, bool existingIsBackBuffer = false);
#endif

    // functions used by SetGlobalLights()
    typedef struct DeviceMultiLightData LightingPixelConstantBuffer;
    void SetLightingPixelConstantBuffer(const LightingPixelConstantBuffer& cbData, const ShadowAttachData* shadowAttachData);
    void SetScissorRect(ScissorRect& scissorRect);

 private:
     // pipeline cache
     PipelineState* _CreatePipelineState(const ResourceName& resourceName, const PipelineStateSetup& setup);

     struct TCachedPipeline
     {
         PipelineState*  m_state;
         uint32_t        m_refCount = 1;
     };

     typedef std::map<uint32_t, TCachedPipeline> TPipelineCache;
     TPipelineCache m_pipelineCache;

private:
    static Device* sm_device;
    ResourcesWrapper* m_resourcesWrapper;
    std::vector<DeviceAttachable*> m_attachables;
    std::vector<DeviceInitable*> m_initables;

    unsigned int m_width;
    unsigned int m_height;
    unsigned int m_downscale = 1;
    LightingConfig m_lightingConfig;
    IShadowCallback* m_shadowCallback;

    std::vector<DebugMarker> m_debugMarkers;

    // PerViewConstantBuffer moved to DeviceTypes.h
    // PerObjectVertexConstantBuffer moved to DeviceTypes.h

    // see cbPerObjectGeneric in GenericPixel.hlsl
    struct PerObjectPixelConstantBuffer
    {
        float               m_opacity;
    };

    CameraVars m_cameraVars;

    class MaterialManager* m_materialManager;
    class TextureManager* m_textureManager;

    bool m_currentPassWireframe;
};

class ScopedDebugEvent
{
public:
    ScopedDebugEvent(class Device* device, const char* text);
    ~ScopedDebugEvent();
private:
    Device* m_device;
};
