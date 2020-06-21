#pragma once
#include "stdafx.h"

class Device;
class Texture;

namespace DebugQuad
{
    void Init(Device* device);

    void BeginView();
    void Queue(Texture* texture, const glm::vec2& pos, const glm::vec2& size);
    void RenderAll(Device* device);

    void Done(Device* device);
}