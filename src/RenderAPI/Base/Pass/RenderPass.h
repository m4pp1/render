#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"
#include "RenderAPI/Base/Texture/TextureLayout.h"
#include "RenderAPI/Base/Texture/TextureView.h"
#include "RenderAPI/Base/Texture/Texture.h"         // for IsDepthStencil()

class Texture;
class RenderPass;

// only really required for vulkan, where caching 'RenderPass'es is advantageous
class RenderPassSetupHasher
{
public:
    virtual void Hash(Texture* texture) = 0;
    virtual void HashBytes(const void* bytes, size_t num) = 0;

    template<typename T>
    void Hash(const T& data)
    {
        HashBytes(&data, sizeof(data));
    }
};

struct RenderPassSetup
{
    enum LoadOp
    {
        LoadOp_Load,        // load previous texture contents
        LoadOp_Clear,       // explicitly clear texture
        LoadOp_DontCare,    // previous contents don't matter (as we will overwrite them)

        num_LoadOp
    };

    struct Base
    {
        std::string             m_name;
        Texture*                m_texture;
        TextureLayout           m_needLayout;
        TextureLayout           m_nextLayout;

        bool IsDepthStencil() const { return m_texture->GetType() == Texture::Type::DepthBuffer; }

        void Hash(RenderPassSetupHasher& hasher) const
        {
            hasher.Hash(m_texture);
            hasher.Hash(m_needLayout);
            hasher.Hash(m_nextLayout);
        }
    };

    // currently, this only really applies on Vulkan
    struct Input : public Base
    {
        void Hash(RenderPassSetupHasher& hasher) const
        {
            Base::Hash(hasher);
            hasher.Hash(m_canBindAsInput);
            hasher.Hash(m_readStencil);
            hasher.Hash(m_viewData.m_mipSlice);
            hasher.Hash(m_viewData.m_arrayIndex);
        }

        bool                    m_canBindAsInput;
        bool                    m_readStencil; // only applies if a depth texture. instead we should define Aspect
        TextureViewData         m_viewData;
    };

    struct Output : public Base
    {
        void Hash(RenderPassSetupHasher& hasher) const
        {
            Base::Hash(hasher);
            hasher.Hash(m_viewData.m_mipSlice);
            hasher.Hash(m_viewData.m_arrayIndex);
            hasher.Hash(m_loadOp);
            hasher.Hash(m_isPresent);
            hasher.Hash(m_isFirstUse);
        }

        TextureViewData         m_viewData;
        LoadOp                  m_loadOp;
        DirectX::XMFLOAT4       m_clearColour;
        bool                    m_isPresent;
        bool                    m_isFirstUse;
    };

    RenderPassSetup() {} // don't call this, it's purely for copy ctor

    RenderPassSetup(const char* name)
        : m_name(name)
    {
    }

    void Hash(RenderPassSetupHasher& hasher) const
    {
        for (const Input& input : m_inputs)
            input.Hash(hasher);

        for (const Output& output : m_outputs)
            output.Hash(hasher);
    }

    std::string                 m_name;
    std::vector<Input>          m_inputs;
    std::vector<Output>         m_outputs;
};

class RenderPass
{
public:
    virtual ~RenderPass() {}

protected:
    RenderPass() {}
    RenderPass(const RenderPass&);
};