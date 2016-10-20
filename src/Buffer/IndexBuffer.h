#pragma once
#include "stdafx.h"

class IndexBuffer
{
public:
    virtual ~IndexBuffer() {}

protected:
    IndexBuffer() {}
    IndexBuffer(const IndexBuffer&);
};
