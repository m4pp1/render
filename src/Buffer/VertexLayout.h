#pragma once
#include "stdafx.h"

class VertexLayout
{
public:
    virtual size_t GetStructSize() const = 0;

protected:
    VertexLayout() {}
    VertexLayout(const VertexLayout&);
};