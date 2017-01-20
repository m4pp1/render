#include "stdafx.h"
#pragma once

class Device;
class Texture;

// any effect which requires other inputs should have them set by additional accessors
class PostProcess
{
public:
    virtual ~PostProcess() {}

    virtual const char* GetName() const = 0;
    virtual void Render(Device* device, Texture* source, Texture* target) = 0;
};
