#pragma once
#include "stdafx.h"

class StructuredBuffer
{
public:
    virtual ~StructuredBuffer() {}

protected:
    StructuredBuffer(const StructuredBuffer&);
    StructuredBuffer() {}
};
