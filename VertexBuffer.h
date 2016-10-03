#pragma once
#include "stdafx.h"
#include "d3d11.h"

class VertexBuffer
{
public:
    friend class Device;

private:
    VertexBuffer(ID3D11InputLayout* layout, ID3D11Buffer* vertexBuffer);
    ID3D11InputLayout* m_layout;
    ID3D11Buffer* m_vertexBuffer;
};