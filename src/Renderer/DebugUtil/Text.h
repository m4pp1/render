#pragma once
#include "stdafx.h"

class Device;

namespace DebugText
{
    void Init(Device* device);

    void BeginView();
    void SetViewMatrix(const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& perspMatrix);
    void Render2D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour);
    void Render3D(const char* text, DirectX::XMVECTOR pos, DirectX::XMFLOAT4 colour);
    void RenderAll();

    void Done();
}