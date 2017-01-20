#include "stdafx.h"
#pragma once

class Device;
class Texture;
class PostProcess;

class PostProcessStack
{
public:
    PostProcessStack(Texture* backBuffer);
    ~PostProcessStack();

    void AddPostProcess(Device* device, PostProcess* effect);

    Texture* GetHead();

    void Render(Device* device);

private:
    struct StackItem
    {
        PostProcess* m_effect;
        Texture* m_texture; // ultimately we can be more efficient than this, by just creating a couple and toggling
    };
    typedef std::vector<StackItem> StackItemVector;

    StackItemVector m_stack;
    Texture* m_backBuffer;
};
