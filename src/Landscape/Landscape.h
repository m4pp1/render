#include "stdafx.h"
#pragma once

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
class DepthStencilState;
class WaterPostProcess;

class Landscape : public TweakClass
{
public:
	friend class WaterPostProcess;

    Landscape(Device* device, const char* heightMap, const char* seaMask);
    ~Landscape();

    void            Update(const float dt, const DirectX::XMFLOAT3& globalLightVector);

    void            SetReflectionTexture(Texture* texture);
    void            SetReflectionCamera(Device* device, Camera* camera);

    void            RenderSky(Device* device);
    void            RenderTerrain(Device* device, bool seaClip);

    virtual void    TweakEventRaised(int id) { RebuildConstantBuffers(); }

    void            RebuildAllShaders(Device* device);

    const DirectX::XMFLOAT3& GetSunPosition() const { return m_sunPosition; }
    float           GetSeaLevel() const;

private:
    void            RenderCommon(Device* device);
    void            RebuildConstantBuffers();
    
    struct VertexCB
    {
        float       m_underSeaThreshold;
    };

    Terrain*        m_terrain;
    Water*          m_water;
	WaterPostProcess*	m_waterPostProcess;

    Texture*        m_heightTexture;
    Texture*        m_roughnessTexture;
    TextureSampler* m_sampler;

    ConstantBuffer* m_vertexConstantBuffer;
    VertexCB        m_vertexCBCopy;

    UnitSphere*     m_sky;
    Material*       m_skyMaterial;
    DepthStencilState*  m_skyDepthStencilState;

    UnitSphere*     m_sun;
    Material*       m_sunMaterial;

    float           m_scale;
    float           m_heightScale;
    float           m_skyScale;

    float               m_sunDistance;
    float               m_sunHeightBodge;
    float               m_sunScale;
    float               m_sunLuma;
    DirectX::XMFLOAT3   m_sunPosition;
};