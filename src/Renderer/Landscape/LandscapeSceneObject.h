#include "stdafx.h"
#pragma once

#include "Renderer/Scene/Object/SceneObject.h"
#include "Tweak/TweakClass.h"

class Device;
class Camera;
class Terrain;
class Water;
class Material;
class Texture;
class TextureSampler;
class ConstantBuffer;
class UnitSphere;
//class DepthStencilState;
class WaterGraphNode;
class GodRaysGraphNode;
class PipelineState;
class ConfigFile;

class LandscapeSceneObject : public SceneObject, public TweakClass
{
public:
    friend class SceneObject;
    struct Setup : public SceneObject::Setup
    {
        Device* device;
        const ConfigFile* config;
        WaterGraphNode* waterPass;
        GodRaysGraphNode* godRaysPass;
    };
	friend class WaterGraphNode;

    ~LandscapeSceneObject();

    float           CalculateCameraFarClip(const Camera& sceneCamera, glm::vec3& hitPos);

    void            Update(const float dt, const glm::vec3& globalLightVector);

    virtual void    Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const;

    const glm::vec3& GetSunPosition() const { return m_sunPosition; }
    float           GetSeaLevel() const;

protected:
    LandscapeSceneObject(const Setup& setup);

private:
    void            RenderSky(Device* device) const;
    void            RenderTerrain(Device* device, bool seaClip) const;
    void            RenderWater(Device* device) const;

    struct SkyPixelCB
    {
        glm::vec3           m_skyHiColour;
        float               m_maxSkyLum;
        glm::vec3           m_skyLoColour;
        float               m_maxCloudLum;

        float               m_tiling;
        float               m_time;
        float               m_wTimeScale;
        float               m_wTimePeriod;

        glm::vec2           m_uvTimeScale;
        float               m_horizonHigh;
        float               m_horizonLow;
    };

    Terrain*            m_terrain;
    WaterGraphNode*     m_waterGraphNode;
    GodRaysGraphNode*   m_godRaysGraphNode;

    SkyPixelCB      m_skyCBCopy;

    UnitSphere*     m_sky;
  //  DepthStencilState*  m_skyDepthStencilState;

    UnitSphere*     m_sun;

    float           m_scale;
    float           m_heightScale;
    float           m_skyScale;
    glm::matrix         m_matrix;

    float               m_sunDistance;
    float               m_sunHeightBodge;
    float               m_sunScale;
    float               m_sunLuma;
    glm::vec3           m_sunPosition;
};