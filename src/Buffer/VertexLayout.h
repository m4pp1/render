#pragma once
#include "stdafx.h"

class VertexLayout
{
public:
    virtual ~VertexLayout() {}

    size_t GetStructSize() const { return m_structSize; }

protected:
    VertexLayout(const size_t structSize) : m_structSize(structSize) {}
    VertexLayout(const VertexLayout&);

private:
    size_t m_structSize;
};