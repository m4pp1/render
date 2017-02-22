#include "stdafx.h"
#pragma once

#include "Tweak/TweakClass.h"

class Device;
class Terrain;
class Water;
class Texture;

class Landscape : public TweakClass
{
public:
    Landscape(Device* device, const char* heightMap, const char* seaMask);
    ~Landscape();

    void            Update(const float dt);
    void            RenderTerrain(Device* device);
    void            RenderWater(Device* device);

    virtual void    TweakEventRaised(int id);

    void            RebuildAllShaders(Device* device);

private:
    Terrain*        m_terrain;
    Water*          m_water;

    Texture*        m_heightTexture;
    Texture*        m_roughnessTexture;

    float           m_scale;
    float           m_heightScale;
};