#pragma once
#include "stdafx.h"
#include "d3d11.h"

class VertexBuffer
{
public:
    friend class Device;
    ~VertexBuffer();

private:
    VertexBuffer(ID3D11InputLayout* layout, UINT layoutStride, ID3D11Buffer* vertexBuffer);
    ID3D11InputLayout* m_layout;
    UINT m_layoutStride; // if we had a layout abstraction, this should go there
    ID3D11Buffer* m_vertexBuffer;
};