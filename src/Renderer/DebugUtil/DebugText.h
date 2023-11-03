#pragma once
#include "stdafx.h"

class Device;

namespace DebugText
{
    enum Align
    {
        Align_Left,
        Align_Right,
    };

    void Init(Device* device);
    void RecalculateFontSize(Device* device);
    const float GetFontHeight();

    void BeginView();
    void SetViewMatrix(const glm::matrix& viewMatrix, const glm::matrix& perspMatrix);
    void Queue2D(const char* text, const glm::vec3& pos, glm::vec4 colour, Align align = Align_Left);
    void Queue3D(const char* text, const glm::vec3& pos, glm::vec4 colour, float scale = 1.0f);
    void RenderAll(Device* device);

    void Done(Device* device);
}