// confusing: this class is derived externally, rather than internally
// so probably doesn't belong in Base/
// not really happy with any of this, but it's a start

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/DeviceTypes.h"
#include "Tweak/TweakClass.h"

class Device;
class RenderPass;
class Material;
struct PipelineStateVariant;

class PostProcess : public TweakClass
{
public:
    PostProcess(const char* name)
        : m_name(name)
        , m_enabled(true) 
        , m_toggledCallbackClass(nullptr)
    {
        char tweakName[256];
        sprintf_s(tweakName, "PostProc.%s.Enabled", m_name);
        RegisterBool(tweakName, m_enabled, 0);
    }
    virtual ~PostProcess()
    {
    }

    struct UniformData
    {
        void Init(void* data, size_t numBytes)
        {
            m_data = data;
            m_numBytes = numBytes;
            m_dirty = true;
        }

        void*                       m_data;
        size_t                      m_numBytes;
        bool                        m_dirty;    // set this from your Update()
    };

    struct TemplateData
    {
        unsigned int                m_width;
        unsigned int                m_height;
    };

    enum LoadOp
    {
        LoadOp_DontCare,
        LoadOp_Clear,
        LoadOp_Load
    };

    struct Vertex
    {
        DirectX::XMFLOAT3 pos;
        DirectX::XMFLOAT2 uv;
    };

    struct PassSetup
    {
        friend struct Pass;
        friend class PassChain;

        static constexpr const char* AttachmentNameSource = "source"; // TODO: use me more!
        static constexpr const char* AttachmentNameDepth = "depth";

        // probably a helper ctor is more useful
        PassSetup(const TemplateData& templateData, const char* name)
            : m_name(name)
            , m_renderCallbackID(-1)
            , m_vertexData(nullptr)
            , m_vertShaderName(nullptr)
            , m_fragShaderName(nullptr)
            , m_vertUniformData(nullptr)
            , m_fragUniformData(nullptr)
            , m_vertShaderDefines("")
            , m_fragShaderDefines("")
            , m_isMainPass(false)
            , m_isResult(false)
            , m_oneShot(false)
            , m_outputLoadOp(LoadOp_DontCare)
            , m_width(templateData.m_width)
            , m_height(templateData.m_height)
            , m_pipelineStateVariant(nullptr)
        {
        }

        void AddColourInput(const char* name)                                   { m_inputs.push_back(name); }
        void AddDepthInput(const char* name)                                    { m_inputs.push_back(name); }
        void AddColourOutput(const char* name, BlendMode blendMode = BlendMode_None, DeviceRenderTargetFormat format = DeviceRenderTargetFormat_DefaultColourTarget) { m_outputs.push_back(OutputRef(name, false, blendMode, format)); }
        void AddDepthOutput(const char* name)                                   { m_outputs.push_back(OutputRef(name, true, BlendMode_None, num_DeviceRenderTargetFormat)); }
        void SetRenderCallback(int callbackID)                                  { m_renderCallbackID = callbackID; }
        void SetVertexData(Vertex* vertexData)                                  { m_vertexData = vertexData; }
        void SetVertShader(const char* name, UniformData* uniformData = nullptr, const char* defines = ""){ m_vertShaderName = name; m_vertUniformData = uniformData; m_vertShaderDefines = defines; }
        void SetFragShader(const char* name, UniformData* uniformData = nullptr, const char* defines = ""){ m_fragShaderName = name; m_fragUniformData = uniformData; m_fragShaderDefines = defines; }
        void SetIsMainPass()                                                    { m_isMainPass = true; } // is the main pass for this PassChain
        void SetIsResult()                                                      { m_isResult = true; } // a PostProcess contains a number of PassSetups, only one will be the result (ie. input of next PostProcess). must be single output
        void SetSize(unsigned int width, unsigned int height)                   { m_width = width; m_height = height; }
        void ReduceSize(int scale)                                              { m_width /= scale; m_height /= scale; }
        void SetOutputLoadOp(LoadOp outputLoadOp)                               { m_outputLoadOp = outputLoadOp; }
        void SetOneShot()                                                       { m_oneShot = true; }
        void SetPipelineStateVariant(const PipelineStateVariant& variant)       { m_pipelineStateVariant = &variant; }

    private:
        struct Base
        {
            Base(const char* name) : m_name(name) {}

            std::string             m_name;
        };

        struct InputRef : public Base
        {
            InputRef(const char* name) : Base(name) {}
        };

        struct OutputRef : public Base
        {
            OutputRef(const char* name, bool isDepth, BlendMode blendMode = BlendMode_None, DeviceRenderTargetFormat format = DeviceRenderTargetFormat_ARGB_Float) 
                : Base(name)
                , m_isDepth(isDepth)
                , m_blendMode(blendMode) // TODO: does this need crc somewhere?
                , m_format(format)
            {}

            bool                        m_isDepth;
            BlendMode                   m_blendMode;
            DeviceRenderTargetFormat    m_format;
        };

    private:
        std::string                 m_name;
        std::vector<InputRef>       m_inputs;
        std::vector<OutputRef>      m_outputs;
        int                         m_renderCallbackID;  // if !=0, we'll callback Render() with this id instead of running the below shader
        Vertex*                     m_vertexData;
        const char*                 m_vertShaderName;
        const char*                 m_fragShaderName;
        UniformData*                m_vertUniformData;
        UniformData*                m_fragUniformData;
        std::string                 m_vertShaderDefines;
        std::string                 m_fragShaderDefines;
        bool                        m_isMainPass;
        bool                        m_isResult;         
        bool                        m_oneShot;
        LoadOp                      m_outputLoadOp;
        unsigned int                m_width;
        unsigned int                m_height;
        const PipelineStateVariant* m_pipelineStateVariant;
    };

    virtual void Update(const TemplateData& templateData) {}
    virtual void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups) = 0;
    virtual void Begin(Device* device) {}
    virtual void Render(Device* device, Material* material, const int callbackID) {} // called if m_debugCallbackID != -1
    virtual void End(Device* device) {}

    const char* GetName() const { return m_name; }
    const bool IsEnabled() const { return m_enabled; }

protected:
    friend class PassChain;

    class ToggledCallbackClass
    {
    public:
        ToggledCallbackClass() {}
        virtual ~ToggledCallbackClass() {}
        virtual void EnableToggled() {}
    };

    void AttachToPassChain(class ToggledCallbackClass* callbackClass) { m_toggledCallbackClass = callbackClass; }

    virtual void TweakEventRaised(int id)
    {
        if (id == 0 && m_toggledCallbackClass)
            m_toggledCallbackClass->EnableToggled();
    }

private:
    const char* m_name;
    bool m_enabled;
    ToggledCallbackClass* m_toggledCallbackClass;
};