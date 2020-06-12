#include "stdafx.h"
#pragma once

class Device;

namespace DebugSphere
{
    void Init(Device* device);

    void BeginView();

    void Queue(const glm::vec3& pos, const float radius, const bool zTest);

    void RenderAll(Device* device);

    void Done(Device* device);
}