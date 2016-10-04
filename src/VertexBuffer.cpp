#include "stdafx.h"
#include "VertexBuffer.h"

VertexBuffer::VertexBuffer(ID3D11InputLayout* layout, UINT layoutStride, ID3D11Buffer* vertexBuffer)
    :   m_layout(layout)
    ,   m_layoutStride(layoutStride)
    ,   m_vertexBuffer(vertexBuffer)
{
    m_layout->AddRef();
}

VertexBuffer::~VertexBuffer()
{
    m_layout->Release();
    m_vertexBuffer->Release();
}