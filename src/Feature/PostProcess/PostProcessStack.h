#include "stdafx.h"
#pragma once

#include "Tweak/TweakClass.h"

class Device;
class Texture;
class PostProcess;

class PostProcessStack : public TweakClass
{
public:
    PostProcessStack(Texture* backBuffer);
    ~PostProcessStack();

    void AddPostProcess(Device* device, PostProcess* effect, const bool enabled = true);
    void SetPostProcessEnabled(PostProcess* effect, bool enabled);

    Texture* GetHead(Device* device);

    void Render(Device* device);

private:
    static const size_t MaxStackSize = 32;

    struct StackItem
    {
        bool Enabled(Device* device) const;

        PostProcess* m_effect;
        Texture* m_texture; // ultimately we can be more efficient than this, by just creating a couple and toggling
        bool m_enabled;
    };
    typedef std::vector<StackItem> StackItemVector;

private:
    Texture* GetTargetFor(Device* device, int stackItem) const;

    StackItemVector m_stack;
    Texture* m_backBuffer;
};
