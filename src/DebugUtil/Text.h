#pragma once
#include "stdafx.h"

class Device;

namespace Text
{
    void Init(Device* device);
    void SetViewMatrix(const DirectX::XMMATRIX& viewMatrix);
    void Render2D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour);
    void Render3D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour);
    void Done();
}