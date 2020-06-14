#pragma once
#include "stdafx.h"

class Device;

namespace DebugText
{
    void Init(Device* device);
    void RecalculateFontSize(Device* device);

    void BeginView();
    void SetViewMatrix(const glm::matrix& viewMatrix, const glm::matrix& perspMatrix);
    void Render2D(const char* text, const glm::vec3& pos, glm::vec4 colour);
    void Render3D(const char* text, const glm::vec3& pos, glm::vec4 colour);
    void RenderAll(Device* device);

    void Done(Device* device);
}