#pragma once
#include "stdafx.h"

class Device;

namespace DebugLine
{
    void Init(Device* device);

    void BeginView();
    void Queue3D(const glm::vec3& start, const glm::vec3& end);
    void RenderAll();

    void Done();
}