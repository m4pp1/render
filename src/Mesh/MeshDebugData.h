#pragma once
#include "stdafx.h"
#include "Buffer/VertexLayoutSetup.h"

#ifdef _DEBUG
    #define MESH_DEBUG
#endif

struct MeshDebugData
{
    VertexLayoutSetup	m_layout;
    unsigned char*		m_streamData;
    size_t       		m_numVertices;
};
