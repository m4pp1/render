#pragma once

#include "stdafx.h"
#include <d3d11_1.h>
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/TextureManager.h"

struct DX11Globals
{
    static const unsigned int MaxRenderTargets = 8;

    DX11Globals();

    void Init(HWND hWnd, const unsigned int width, const unsigned int height, Device* device);
    void Done();

    void Attach();
    void Detach();

    void Shadow_Attach(Texture* shadowTexture, const TextureSamplerSetup& samplerSetup, ShadowAttachData& outShadowAttachData);
    void Shadow_Detach(ShadowAttachData& shadowAttachData);

    DXGI_FORMAT SRGBiseFormat(DXGI_FORMAT format);

    // if your shader uses depthStencil as a texture source (ie. a 'ShaderResource'), you need to set readOnlyDepthStencil or dx will NULL the input texture
    void SetRenderTargets(ID3D11RenderTargetView** renderTargetViews, unsigned int numRenderTargets, ID3D11DepthStencilView* depthStencilView /*Texture* depthStencil, const bool readOnlyDepthStencil = false*/);

    bool IsWindowRectUpToDate(UINT& newWidth, UINT& newHeight);
    void RecreateSwapChain(UINT newWidth, UINT newHeight);

    void SetDefaultScissor();

    void BeginFrame();
    void BeginView();

    void ClearCurrentDepthStencil();

    void ClearShaderResources();
    static const size_t MaxShaderSlots = 16;
    static const size_t ShadowSlot = 15;
    void GetGlobalShaderResources(ShaderType shaderType, struct ID3D11ShaderResourceView** srv, struct ID3D11SamplerState** sampler, const size_t maxSlots);
    void SetShadowData(struct ID3D11ShaderResourceView* srv, struct ID3D11SamplerState* sampler);
    void SetShaderResources(ShaderType shaderType, struct ID3D11ShaderResourceView* const* srvs, struct ID3D11SamplerState* const* samplers, const UINT num); // only needed for internal dx11 use

    void SetVertexConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer);
    void SetPixelConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer);

    void SetGlobalBuffer(const Device::GlobalBufferType bufferType, StructuredBuffer* structuredBuffer);

    void* MapGenericBuffer(class DX11Buffer* buffer);
    void UnmapGenericBuffer(class DX11Buffer* buffer);

    void SetCamera(const PerViewConstantBuffer& cb);
    void SetLightingPixelConstantBuffer(const DeviceMultiLightData& cbData, const ShadowAttachData* shadowAttachData);
    void SetObjectRenderData(const ObjectRenderData& renderData, const PerObjectVertexConstantBuffer& vcb);

    void WriteNextTimestamp(const char* name);

    void PrePresent();
    void PostPresent();

    const PassTimingVector& GetPassTimings() const { return m_passTimings; }

public:
    // public for ease of external use
    IDXGISwapChain* m_swapChain;
    ID3D11Device* m_device;
    ID3D11DeviceContext* m_immediateContext;
    ID3DUserDefinedAnnotation* m_annotation;
    class DX11RenderTargetTexture* m_backBuffer;
    RECT m_viewportRect;
    class DX11VertexShader* g_currVertexShader;

private:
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

    void CreateNullTextureAndSampler();

    void CreateQueries();
    void DestroyQueries();
    void FrameStartQueries();
    void FrameEndQueries();
    void ReadQueryResults();

    void InternalSetRenderTargets(UINT numViews, ID3D11RenderTargetView *const *ppRenderTargetViews, ID3D11DepthStencilView *pDepthStencilView);
    void InternalSetViewport(const struct D3D11_VIEWPORT& viewport);

private:
    HWND m_hWnd;

    Device* g_device; // try to minimise use of this as it's confusing

    unsigned int m_width;
    unsigned int m_height;

    Texture* m_nullTexture;
    TextureSampler* m_nullSampler;

    class DX11DepthStencilTexture* m_mainDepthStencilTexture;
    ID3D11ShaderResourceView*   m_globalSRV[num_ShaderType][MaxShaderSlots];
    ID3D11SamplerState*         m_globalSampler[num_ShaderType][MaxShaderSlots];

    // retained for Clear(), though likely can expand use for debugging
    struct CurrentRenderTargets
    {
        struct ID3D11RenderTargetView* m_rtView[MaxRenderTargets];
        unsigned int m_numTargets;

        struct ID3D11DepthStencilView* m_depthStencilView;
    } m_currentRenderTargets;

    class ConstantBuffer*   m_perViewConstantBuffer;
    class ConstantBuffer*   m_perObjectVertexConstantBuffer;
    class ConstantBuffer*   m_perObjectPixelConstantBuffer;
    class ConstantBuffer*   m_lightingPixelConstantBuffer;
    class ConstantBuffer*   m_boneMatrixConstantBuffer; // SetBoneMatrices()

    static const size_t QueryPoolRingBufferSize = 8;
    struct FrameQuery
    {
        static const size_t MaxQueries = 64;
        ID3D11Query* m_disjointQuery;
        ID3D11Query* m_query[MaxQueries];
        const char* m_queryName[MaxQueries];
        int m_queryIndex;
    } m_frameQuery[QueryPoolRingBufferSize];
    size_t m_frameWriteIndex;
    PassTimingVector m_passTimings;
};

extern DX11Globals gDX11;
