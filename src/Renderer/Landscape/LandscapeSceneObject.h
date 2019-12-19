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
class WaterPass;
class GodRaysPass;
class PipelineState;

class LandscapeSceneObject : public SceneObject, public TweakClass
{
public:
	friend class WaterPass;

    LandscapeSceneObject(Device* device, const char* heightMap, const char* seaMask, WaterPass* waterPass, GodRaysPass* godRaysPass);
    ~LandscapeSceneObject();

    void            Update(const float dt, const DirectX::XMFLOAT3& globalLightVector);

    virtual void    Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const;

    virtual void    TweakEventRaised(int id) { RebuildConstantBuffers(); }

    void            RebuildAllShaders(Device* device);

    const DirectX::XMFLOAT3& GetSunPosition() const { return m_sunPosition; }
    float           GetSeaLevel() const;

private:
    void            RenderSky(Device* device) const;
    void            RenderTerrain(Device* device, bool seaClip) const;
    void            RenderWater(Device* device) const;

    void            RebuildConstantBuffers();
    
    struct VertexCB
    {
        float       m_underSeaThreshold;
    };

    struct SkyPixelCB
    {
        DirectX::XMFLOAT3   m_skyHiColour;
        float               m_maxSkyLum;
        DirectX::XMFLOAT3   m_skyLoColour;
        float               m_maxCloudLum;

        float               m_tiling;
        float               m_time;
        float               m_wTimeScale;
        float               m_wTimePeriod;

        DirectX::XMFLOAT2   m_uvTimeScale;
        float               m_horizonHigh;
        float               m_horizonLow;
    };

    Terrain*        m_terrain;
    WaterPass*      m_water;
    GodRaysPass*    m_godRaysPass;

    ConstantBuffer* m_vertexConstantBuffer;
    VertexCB        m_vertexCBCopy;

    SkyPixelCB      m_skyCBCopy;

    UnitSphere*     m_sky;
  //  DepthStencilState*  m_skyDepthStencilState;

    UnitSphere*     m_sun;

    float           m_scale;
    float           m_heightScale;
    float           m_skyScale;
    DirectX::XMMATRIX   m_matrix;

    float               m_sunDistance;
    float               m_sunHeightBodge;
    float               m_sunScale;
    float               m_sunLuma;
    DirectX::XMFLOAT3   m_sunPosition;
};