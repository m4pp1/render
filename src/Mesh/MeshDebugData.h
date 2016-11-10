#pragma once
#include "stdafx.h"
#include "Buffer/VertexLayoutSetup.h"
#include "DebugUtil/Options/MeshOptions.h"

struct MeshDebugData
{
    VertexLayoutSetup	m_layout;
    unsigned char*		m_streamData;
    size_t       		m_numVertices;
};
