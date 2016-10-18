#pragma once
#include "stdafx.h"

class VertexLayout;

class VertexBuffer
{
public:
    virtual ~VertexBuffer() {}

protected:
    VertexBuffer(const VertexBuffer&);
    VertexBuffer() {}
};