#include "stdafx.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#include "Renderer/Pass/Base/Graph.h" // currently only for GraphPass::m_name, but likely this class will become more callback based
#include "RenderAPI/Device.h"

//
//
//

namespace GraphBuilder2
{
    //
    // Scale
    //

    Scale Scale::FromDivisor(float Divisor)
    {
        Scale scale;
        scale.m_fromBuilderParams = true;
        scale.m_builderParamsDivisor = Divisor;

        return scale;
    }

    Scale Scale::FromDimensions(uint X, uint Y, uint Z)
    {
        Scale scale;
        scale.m_fromBuilderParams = false;
        scale.m_sizeX = X;
        scale.m_sizeY = Y;
        scale.m_sizeZ = Z;

        return scale;
    }

    Scale Scale::ForcedNative()
    {
        Scale scale;
        scale.m_fromBuilderParams = false;
        scale.m_sizeX = Device::Get()->GetUnscaledWidth();
        scale.m_sizeY = Device::Get()->GetUnscaledHeight();
        scale.m_sizeZ = 1;
        return scale;
    }

    //
    // BuilderParams helpers
    //

    ResourceHandle BuilderParams::GetLastEnabled() const
    {
        return m_builder->FindResourceByName(GraphBuilder::PassSetup::AttachmentNameLastEnabled);
    }

    ResourceHandle BuilderParams::GetSceneAlias(const Scene scene, SceneOutput sceneOutput) const
    {
        assert(scene < Scene::Num);
        assert(sceneOutput < SceneOutput::Num);
        return m_builder->m_aliases[(uint)scene][(uint)sceneOutput];
    }

    //
    // Builder
    //

    Builder::Builder(Graph* graph, BuilderParams& builderParams)
        : m_graph(graph)
        , m_builderParams(builderParams)
    {
        for (uint scene = 0; scene < (uint)Scene::Num; ++scene)
            for (uint output = 0; output < (uint)SceneOutput::Num; ++output)
                m_aliases[scene][output] = ResourceHandle::Invalid;
    }

    //
    //
    //

    ResourceHandle Builder::AddResource(const ResourceData& data)
    {
        int handle = m_resources.size();
        m_resources.push_back(data);
        return (ResourceHandle)handle;
    }

    ResourceHandle Builder::CreateColourOutput(const char* name, uint numMips, uint numLayers, DeviceRenderTargetFormat format, const Scale* outputScale)
    {
        return CreateGenericOutput(name, format, numMips, numLayers, outputScale, GraphBuilder::OutputType::Default);
    }

    ResourceHandle Builder::CreateDepthOutput(const char* name, uint numMips, uint numLayers, const Scale* outputScale)
    {
        return CreateGenericOutput(name, num_DeviceRenderTargetFormat, numMips, numLayers, outputScale, GraphBuilder::OutputType::Depth);
    }

    ResourceHandle Builder::CreateCPUOutput(const char* name, DeviceRenderTargetFormat format, const Scale* outputScale)
    {
        return CreateGenericOutput(name, format, 1, 1, outputScale, GraphBuilder::OutputType::CPU);
    }

    ResourceHandle Builder::CreateGenericOutput(const char* name, DeviceRenderTargetFormat format, uint numMips, uint numLayers, const Scale* outputScale, int outputType)
    {
        ResourceData data(ResourceType::Attachment, name);

        uint sx = m_builderParams.GetDefaultW();
        uint sy = m_builderParams.GetDefaultH();
        uint sz = 1;

        if (outputScale)
        {
            if (outputScale->m_fromBuilderParams)
            {
                sx /= outputScale->m_builderParamsDivisor;
                sy /= outputScale->m_builderParamsDivisor;
                // scaling z feels like a bad idea ;)
            }
            else
            {
                sx = outputScale->m_sizeX;
                sy = outputScale->m_sizeY;
                sz = outputScale->m_sizeZ;
            }
        }

        data.m_attachment = m_graph->Attach_CreateAndAddAttachment(
            name, 
            format, 
            sx,
            sy,
            sz,
            numMips,
            numLayers,
            (GraphBuilder::OutputType)outputType);

        return AddResource(data);
    }

    //
    //
    //

    ResourceHandle Builder::FindResourceByName(const char* name)
    {
        ResourceData data(ResourceType::Attachment, name);

        // check if previously added
        for (int resourceIndex = 0; resourceIndex < m_resources.size(); ++resourceIndex)
        {
            const ResourceData& resource = m_resources[resourceIndex];
            if (resource.m_resourceType == ResourceType::Attachment)
                if (resource.m_resourceName == name)
                {
                    // >> 
                    // - reserved names shouldn't be fetched from the cache,
                    //   at the very least they should supply or infer context (from 'the current GraphNode we calling Build on' and 'the last added GraphPass'
                    // - afaics this currently this doesn't matter much as the attachment pointer isn't passed to Graph.
                    //   i'm handling it here anyway, because it's weird :P
                    if (name == GraphBuilder::PassSetup::AttachmentNameSource ||
                        name == GraphBuilder::PassSetup::AttachmentNameLastEnabled)
                    {
                        // - if we break here, we will fetch and store the correct data.m_attachment for the context, 
                        //   but Builder::AddPass() use the name instead (inRes.m_resourceName), due to legacy interface
                        // - providing we preserve the name ("source" etc), then it will be able to resolve this inside the code AddPass() calls,
                        //   ie. Graph::Attach_AddPassSetup()
                        // - ideally, we'd instead pass data pointers into Graph somehow (which i think avoids any name corruption)
                        break;
                    }
                    // <<

                    return (ResourceHandle)resourceIndex;
                }
        }

        // create new resource
        data.m_attachment = m_graph->Attach_FindAttachmentByName(name, m_builderParams.m_sourcePass, m_builderParams.m_lastEnabledPass);
        assert(data.m_attachment);

        return AddResource(data);
    }

    //
    //
    //

    ResourceHandle Builder::CreateFileInput(const char* filename)
    {
        ResourceData data(ResourceType::QueuedFileInput, "dummy");

        data.m_inputFilenames.push_back(filename);

        return AddResource(data);
    }

    ResourceHandle Builder::CreateFileArrayInput(const char** filenames, const size_t numNames)
    {
        ResourceData data(ResourceType::QueuedFileInput, "dummy");

        for (size_t i = 0; i < numNames; ++i)
            data.m_inputFilenames.push_back(filenames[i]);

        return AddResource(data);
    }

    //
    //
    //

    void Builder::SetAlias(const Scene scene, const SceneOutput sceneOutput, ResourceHandle resource)
    {
        assert(scene < Scene::Num);
        assert(sceneOutput < SceneOutput::Num);
        m_aliases[(uint)scene][(uint)sceneOutput] = resource;
    }

    //
    // TODO: this doesn't need to be 3 functions any more, but leaving it for now, i'd like callback passes to come back, when i've sanitised them
    //

    void Builder::CommonSetupOutputs(const PassSetup& inPassSetup, GraphBuilder::PassSetup& outPassSetup)
    {
        for (const OutputRef& inRef : inPassSetup.m_outputs)
        {
            const ResourceData& inRes = m_resources[(size_t)inRef.m_hResource];
            assert(inRes.m_resourceType == ResourceType::Attachment);

            // workaround: we can't call AddColourOutput(), AddDepthOutput(), AddCPUOutput() or even AddPrebuiltOutput() because we've already created the output
            // but since Graph::Attach_AddPassSetup() calls Attach_FindAttachmentByName() anyway, we should be ok
            GraphBuilder::PassSetup::OutputRef outRef(
                inRes.m_resourceName.c_str(),
                (GraphBuilder::OutputType)-1, // forcibly pass garbage
                inRef.m_blendMode,
                inRef.m_loadOp,
                inRef.m_format,
                inRef.m_clearColour ? inRef.m_clearColour : nullptr,
                inRef.m_viewData.m_numMips,
                inRef.m_viewData.m_baseMip,
                inRef.m_viewData.m_numLayers,
                inRef.m_viewData.m_baseLayer);
            outPassSetup.AddPrebuiltOutput(outRef);
        }

        if (inPassSetup.m_isResult)
            outPassSetup.SetIsResult();
        if (inPassSetup.m_oneShot) // is
            outPassSetup.SetOneShot();
        outPassSetup.SetDepth(inPassSetup.m_depth); // don't think this is used in other places

        if (inPassSetup.m_callbackID != -1)
            outPassSetup.SetRenderCallback(inPassSetup.m_callbackID);

        // #WeirdCallback
        if (inPassSetup.m_dynamicVertexData)
            outPassSetup.SetDynamicVertexData(inPassSetup.m_dynamicVertexData);
        outPassSetup.SetConstVertexData(inPassSetup.m_constVertexData);
        outPassSetup.SetDepthTest(inPassSetup.m_depthStencil.m_depthTest);
        outPassSetup.SetDepthWrite(inPassSetup.m_depthStencil.m_depthWrite);
        if (inPassSetup.m_depthStencil.m_stencilPassIfSet)
            outPassSetup.SetStencilTest(GraphBuilder::StencilTest_IfSet);
        else if (inPassSetup.m_depthStencil.m_stencilPassIfClear)
            outPassSetup.SetStencilTest(GraphBuilder::StencilTest_IfClear);
        outPassSetup.SetStencilClear(inPassSetup.m_depthStencil.m_stencilClear);
        if (inPassSetup.m_pipelineStateVariant)
            outPassSetup.SetPipelineStateVariant(*inPassSetup.m_pipelineStateVariant);
        outPassSetup.SetEnabledFlagPtr(inPassSetup.m_enabledFlagPtr);

        // fairly weird struct abuse
        for (int i = 0; i < num_ShaderType; ++i)
        {
            const GraphBuilder2::ShaderData& inShaderData = inPassSetup.m_shaderData[i];

            // copy the common ShaderCodeSetup sections and fix m_type
            GraphBuilder::ShaderData outShaderData(inShaderData);
            ShaderType type = (ShaderType)i;
            outShaderData.m_type = type;

            // copy members which coexist in GraphBuilder::ShaderData and GraphBuilder2::ShaderData
            outShaderData.m_uniformData = inShaderData.m_uniformData;
            outShaderData.m_storageData = inShaderData.m_storageData;

            // call the appropriate GraphBuilder::PassSetup method
            switch (type)
            {
            case ShaderType_Vert:
                outPassSetup.SetVertShader((GraphBuilder::VertShaderData&)outShaderData);
                break;
            case ShaderType_Frag:
                outPassSetup.SetFragShader((GraphBuilder::FragShaderData&)outShaderData);
                break;
            }
        }
    }

    void Builder::AddPass(const char* passName, const PassSetup& inPassSetup)
    {
        GraphBuilder::PassSetup outPassSetup(m_builderParams.m_templateData, passName);
        CommonSetupOutputs(inPassSetup, outPassSetup);

        for (const InputRef& inRef : inPassSetup.m_inputs)
        {
            const ResourceData& inRes = m_resources[(size_t)inRef.m_hResource];
            switch (inRes.m_resourceType)
            {
            case ResourceType::Attachment:
                {
                    // Add[Colour|Depth|CPU]Output()
                    Aspect inAspect = (Aspect)0;
                    switch (inRes.m_attachment->m_type)
                    {
                    case GraphBuilder::OutputType::Default:
                    case GraphBuilder::OutputType::CPU:
                        inAspect = Aspect::Colour;
                        break;
                    case GraphBuilder::OutputType::Depth:
                        inAspect = (Aspect)((int)Aspect::Depth | (int)Aspect::Stencil);
                        break;
                    }
                    assertm((int)inRef.m_aspect & (int)inAspect, "sampler %s requested aspect x%x not supported by attachment %s (x%x)", inRef.m_samplerName, inRef.m_aspect, inRes.m_resourceName.c_str(), inAspect);

                    // TODO: passing by inRes.m_resourceName instead of data.m_attachment isn't ideal, but see comment in Builder::FindResourceByName()
                    switch (inRef.m_aspect)
                    {
                    case Aspect::Colour:
                        {
                            uint8_t mipIndex, layerIndex;
                            ViewDataToTexutreViewData(inRef.m_viewData, mipIndex, layerIndex);

                            outPassSetup.AddFragColourPassInput(inRef.m_samplerName, inRes.m_resourceName.c_str(), mipIndex, layerIndex, inRef.m_samplerSetup);
                        }
                        break;
                    case Aspect::Depth:
                        outPassSetup.AddFragDepthPassInput(inRef.m_samplerName,inRes.m_resourceName.c_str(), inRef.m_skipDescriptorWrite);
                        break;
                    case Aspect::Stencil:
                        outPassSetup.AddFragStencilPassInput(inRef.m_samplerName, inRes.m_resourceName.c_str());
                        break;
                    }
                }
                break;

            case ResourceType::QueuedFileInput:
                // in: CreateFileInput() and CreateFileArrayInput()
                if (inRes.m_inputFilenames.size() == 1)
                {
                    switch (inRef.m_shaderType)
                    {
                    case ShaderType_Vert:
                        outPassSetup.AddVertFileInput(inRef.m_samplerName, inRes.m_inputFilenames[0].c_str(), inRef.m_forceLinear, inRef.m_samplerSetup);
                        break;

                    case ShaderType_Frag:
                        outPassSetup.AddFragFileInput(inRef.m_samplerName, inRes.m_inputFilenames[0].c_str(), inRef.m_forceLinear, inRef.m_samplerSetup);
                        break;
                    }
                }
                else
                {
                    std::vector<const char*> inNames;
                    for (const std::string& inName : inRes.m_inputFilenames)
                        inNames.push_back(inName.c_str());

                    switch (inRef.m_shaderType)
                    {
                    case ShaderType_Vert:
                        outPassSetup.AddVertFileArrayInput(inRef.m_samplerName, inNames.data(), inNames.size(), inRef.m_forceLinear, inRef.m_samplerSetup);
                        break;

                    case ShaderType_Frag:
                        outPassSetup.AddFragFileArrayInput(inRef.m_samplerName, inNames.data(),inNames.size(), inRef.m_forceLinear, inRef.m_samplerSetup);
                        break;
                    }
                }
                break;
            }
        }

        for (const MaterialSetup::CustomSamplerSetup& setup : inPassSetup.m_customSamplerSetups)
        {
            assert(setup.m_shaderType == ShaderType_Frag);
            outPassSetup.AddFragCustomSampler(setup.m_bufferName, setup.m_samplerSetup, setup.m_skipDescriptorWrite); // TODO: this unpacking feels weird, how is it used later
        }

        Common_CreatePasss(outPassSetup);
    }

    void Builder::Common_CreatePasss(const GraphBuilder::PassSetup& outPassSetup)
    {
        GraphPass* newPass = m_graph->Attach_AddPassSetup(
            outPassSetup,
            m_builderParams.m_sourcePass,
            m_builderParams.m_lastEnabledPass,
            m_builderParams.m_callerNode,
            m_builderParams.m_isNewNode);

        m_graph->Attach_PostAddUpdateBuilderParams(outPassSetup, newPass, m_builderParams);
    }

    //
    //
    //

    void Builder::ViewDataToTexutreViewData(const ViewData& inViewData, uint8_t& mipIndex, uint8_t& layerIndex) const
    {
        // TextureViewData isn't super-flexible, but ViewData is a good target, so just map what we can for now
        assert(inViewData.m_numLayers == 1 || inViewData.m_numLayers == ViewData::AllLayers);
        assert(inViewData.m_numMips == 1 || inViewData.m_numMips == ViewData::AllMips);

        mipIndex = (inViewData.m_baseMip == ViewData::AllMips) ? TextureViewData::AllMips : inViewData.m_baseMip;
        layerIndex = (inViewData.m_baseLayer == ViewData::AllLayers) ? TextureViewData::AllLayers : inViewData.m_baseLayer;
    }
}
