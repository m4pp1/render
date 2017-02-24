#include "stdafx.h"
#pragma once

#include "Tweak/TweakClass.h"

class Device;
class Terrain;
class Water;
class Texture;
class TextureSampler;
class ConstantBuffer;
class UnitSphere;
class RasteriserState;
class DepthStencilState;

class Landscape : public TweakClass
{
public:
    Landscape(Device* device, const char* heightMap, const char* seaMask);
    ~Landscape();

    void            Update(const float dt);

    void            RenderSky(Device* device);
    void            RenderTerrain(Device* device);
    void            RenderWater(Device* device);

    virtual void    TweakEventRaised(int id) { RebuildConstantBuffers(); }

    void            RebuildAllShaders(Device* device);

private:
    void            RenderCommon(Device* device);
    void            RebuildConstantBuffers();
    
    struct VertexCB
    {
        float       m_underSeaThreshold;
    };

    Terrain*        m_terrain;
    Water*          m_water;

    Texture*        m_heightTexture;
    Texture*        m_roughnessTexture;
    TextureSampler* m_sampler;

    ConstantBuffer* m_vertexConstantBuffer;
    VertexCB        m_vertexCBCopy;

    UnitSphere*     m_sky;
    RasteriserState*m_skyRasteriserState;
    Texture*        m_skyTexture;
    DepthStencilState*  m_skyDepthStencilState;

    float           m_scale;
    float           m_heightScale;
    float           m_skyScale;
};