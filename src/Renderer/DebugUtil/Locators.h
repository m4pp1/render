#pragma once
#include "stdafx.h"

class Device;

namespace Locators
{
    void Init(Device* device);

    void BeginFrame();
    void Queue(const DirectX::XMMATRIX& matrix);
    void RenderAll();

    void Done();
}
