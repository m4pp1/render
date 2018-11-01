#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "Renderer/DebugUtil/Options/MeshOptions.h"

struct MeshDebugData
{
    VertexLayoutSetup	m_layout;
    unsigned char*		m_streamData;
    size_t       		m_numVertices;
};
