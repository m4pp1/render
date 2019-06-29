// i *think* this is now legacy and we exclusively Material::MapUniformBuffer() now
#pragma once
#include "stdafx.h"

class ConstantBuffer
{
public:
    virtual ~ConstantBuffer() {}

protected:
    ConstantBuffer() {}
    ConstantBuffer(const ConstantBuffer&);
};