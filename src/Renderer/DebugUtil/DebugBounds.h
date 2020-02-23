#pragma once
#include "stdafx.h"

class Device;
class Bounds;

namespace DebugBounds
{
    void Init(Device* device);

    void BeginView();
    void Queue(const Bounds& bounds, const DirectX::XMMATRIX& transform, const bool depthTest);
    void RenderAll();

    void Done();
}