#pragma once
#include "stdafx.h"

class Device;

namespace Locators
{
    void Init(Device* device);
    void Render(const DirectX::XMMATRIX& matrix);
    void Done();
}
