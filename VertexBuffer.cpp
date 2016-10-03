#include "stdafx.h"
#include "VertexBuffer.h"

VertexBuffer::VertexBuffer(ID3D11InputLayout* layout, ID3D11Buffer* vertexBuffer)
    :   m_layout(layout)
    ,   m_vertexBuffer(vertexBuffer)
{
}
