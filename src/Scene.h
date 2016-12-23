#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Maths/Bounds.h"

class Device;

class Scene
{
public:
    Scene();
    ~Scene();

    SceneObject* Import(const char* filename);

    void Update(float dt);
    void Render(Device* device);

    Bounds CalcBounds() const;

private:
    SceneObject* m_root;

    const size_t SmoothFrames = 32;
    std::vector<float> m_recentDT;
};