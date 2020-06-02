#pragma once
#include "stdafx.h"

class Device;

namespace DebugLocator
{
    void Init(Device* device);

    void BeginView();
    void Queue(const glm::matrix& matrix);
    void RenderAll();

    void Done();
}
