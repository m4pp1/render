#pragma once
#include "stdafx.h"

class Device;

namespace DebugLine
{
    void Init(Device* device);

    void BeginView();
    void Queue3D(const glm::vec3& start, const glm::vec3& end); // red
    void Queue3D(const glm::vec3& start, const glm::vec3& end, const glm::vec3& colour);
    void RenderAll(Device* device);

    void Done(Device* device);
}