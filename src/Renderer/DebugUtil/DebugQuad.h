#pragma once
#include "stdafx.h"

class Device;
class Texture;

namespace DebugQuad
{
    void Init(Device* device);

    void BeginView();
    void Queue(Texture* texture, const glm::vec2& pos, const glm::vec2& size);
    void BeginFrame(Device* device);
    void PreRender(Device* device);
    void RenderAll(Device* device);
    void PostRender(Device* device);
    void EndFrame(Device* device);

    void Done(Device* device);
}