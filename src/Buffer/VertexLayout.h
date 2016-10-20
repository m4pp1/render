#pragma once
#include "stdafx.h"

class VertexLayout
{
public:
    virtual ~VertexLayout() {}

    virtual size_t GetStructSize() const = 0; // TODO: this needn't be a virtual, we could use a member (which is set elsewhere)

protected:
    VertexLayout() {}
    VertexLayout(const VertexLayout&);
};