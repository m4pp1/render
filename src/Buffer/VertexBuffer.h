#pragma once
#include "stdafx.h"

class VertexLayout;

class VertexBuffer
{
public:
    virtual ~VertexBuffer() {}
    const VertexLayout* GetLayout() { return m_layout; }

protected:
    VertexBuffer(VertexLayout* layout) {}
    VertexBuffer(const VertexBuffer&);

    VertexLayout* m_layout; // nb. not reference counted
};