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