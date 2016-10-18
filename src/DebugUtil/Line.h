#pragma once
#include "stdafx.h"

class Device;

namespace Line
{
    void Init(Device* device);
    void Render3D(DirectX::XMVECTOR start, DirectX::XMVECTOR end);
    void Done();
}