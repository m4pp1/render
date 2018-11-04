#pragma once
#include "stdafx.h"

class Device;

namespace Line
{
    void Init(Device* device);

    void BeginFrame();
    void Queue3D(DirectX::XMVECTOR start, DirectX::XMVECTOR end);
    void RenderAll();

    void Done();
}