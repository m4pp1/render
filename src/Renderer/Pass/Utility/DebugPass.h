// TODO: 
// - since we generally issue our calls from within a scene render, 
//   this really should be done as part of BaseScenePostProcess (or we duplicate per Scene).
//   the problem with that is our debug output would end up post-processed :S
// - these are reset per-view, this means any queueing before the view begins will be lost.
//   potentially we'd have some 'non view' lists for each, and a per-frame reset
#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceTimer.h"
#include "Maths/Smooth.h"

class DebugQueue;

class DebugPass : public Pass, public DeviceInitable
{
public:
    DebugPass();
    ~DebugPass();

    // DeviceInitable interface
    void Init(Device* device) override;
    void Done(Device* device) override;
    void BeginView(Device* device) override;
    void SetCamera(Camera* camera) override;

    //
    void FrameReset();
    DebugQueue* GetDebugQueue() { return m_debugQueue; }
    void SetShadowCameraMatrix(const glm::matrix& shadowCameraMatrix) { m_shadowCameraMatrix = shadowCameraMatrix; m_hasShadowCamera = true; }
    void SetStats(const FrameStats& frameStats, const glm::vec2& resolution);
    void SetPassTimings(const PassTimingVector& timings);
    void SetLightCamera(Camera* lightCamera) { m_lightCamera = lightCamera; }
    void SetHitPos(const bool hit, const glm::vec3& hitPos) { m_hit = hit; m_hitPos = hitPos; }

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups) override
    {
        SubPassSetup setup(templateData, "debug");
        setup.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_None, LoadOp_Load);
        setup.AddDepthOutput(SubPassSetup::AttachmentNameDepth);
        setup.SetRenderCallback(0);
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }

    void Update(const TemplateData& templateData) override;
    bool MayNeedAdditionalTransitions() override { return true; }
    void GetAdditionalTransitions(const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& outputTextures, std::vector<AdditionalTransition>& additionalTransitions) override;
    void Begin(Device* device) override;
    void PreRender(Device* device, const std::vector<Texture*>& inputTextures) override;
    void Render(Device* device, const RenderData& renderData) override;
    void End(Device* device) override;

    void TweakEventRaised(int id) override;

private:
    void FrameEnd();

    enum
    {
        ECallback_Capture,
    };

    void NextTexture();

    char m_statusText[256];

    FrameStats m_frameStats;
    glm::vec2 m_resolution;
    Smooth<32> m_engineTime, m_acquireTime, m_presentTime, m_osTime, m_totalTime, m_fillTilesTime, m_gatherTime;

    float m_gpuTime;
    bool m_beginViewCalled;
    std::vector<PassTimingVector> m_timingHistory;
    PassTimingVector m_timings;

    Texture* m_texture;
    int m_textureLayer;
    glm::vec2 m_buttonMin, m_buttonMax;
    int m_lastButtons;

    DebugQueue* m_debugQueue;
    bool m_captureToQueue;

    glm::matrix m_shadowCameraMatrix;
    bool m_hasShadowCamera;

    bool m_renderFrustum;
    bool m_captureFrustum;
    Camera* m_lightCamera = nullptr;

    bool m_hit = false;
    glm::vec3 m_hitPos;
};
