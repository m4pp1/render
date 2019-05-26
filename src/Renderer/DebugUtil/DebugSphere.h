#include "stdafx.h"
#pragma once

class Device;

namespace DebugSphere
{
    void Init(Device* device);

    void BeginView();

    void Queue(const DirectX::XMVECTOR pos, const float radius, const bool zTest);
    inline void Queue(const DirectX::XMFLOAT3& pos, const float radius, const bool zTest) { Queue(DirectX::XMLoadFloat3(&pos), radius, zTest); }

    void RenderAll();

    void Done();
}