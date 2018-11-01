#include "stdafx.h"
#pragma once

#include "Tweak/TweakClass.h"

class Device;
class Texture;
class PostProcess;

class PostProcessStack : public TweakClass
{
public:
	static const int Flag_StartDisabled = 0x01;
    static const int Flag_NoTweakGroup  = 0x02;

    PostProcessStack(Texture* backBuffer);
    ~PostProcessStack();

    void AddPostProcess(Device* device, PostProcess* effect, const int flags = 0, const int forcedIndex = -1); // index -1 = add to tail
	void RemovePostProcess(Device* device, PostProcess* effect);
    void SetPostProcessEnabled(PostProcess* effect, bool enabled);

    Texture* GetHead(Device* device);

    void Render(Device* device);

private:
    static const size_t MaxStackSize = 32;

    struct StackItem
    {
        PostProcess* m_effect;
        Texture* m_texture; // ultimately we can be more efficient than this, by just creating a couple and toggling
    };
    typedef std::vector<StackItem> StackItemVector;

	StackItemVector::iterator FindEffect(PostProcess* effect);

private:
    Texture* GetTargetFor(Device* device, int stackItem) const;

    StackItemVector m_stack;
    Texture* m_backBuffer;
};
