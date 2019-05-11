#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/PostProcess/PostProcess.h"
#include "Renderer/Camera/CameraInput.h"
#include "RenderAPI/Device.h"

class DebugPostProcess : public PostProcess
{
public:
    DebugPostProcess()
        : PostProcess("debug")
    {
    }

protected:
    void GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
    {
        PassSetup passSetup(templateData, "debug");
        passSetup.AddColourOutput(PassSetup::AttachmentNameSource);
        passSetup.SetOutputLoadOp(LoadOp::LoadOp_Load);
        passSetup.SetRenderCallback(0);
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }

    void Render(Device* device, Material* material, const int callbackID)
    {
#if 0
        DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(sceneCentre);
        Locators::Queue(matrix);
#endif

        //Sphere::Queue(sceneCentre, 20.0f, true); // test sphere

        CameraInput::DebugRender(device);

        device->DebugRender();
    }
};
