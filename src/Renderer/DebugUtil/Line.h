#pragma once
#include "stdafx.h"

class Device;

namespace DebugLine
{
    void Init(Device* device);

    void BeginView();
    void Queue3D(DirectX::XMVECTOR start, DirectX::XMVECTOR end);
    void RenderAll();

    void Done();
}