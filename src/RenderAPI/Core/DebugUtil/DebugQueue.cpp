#include "stdafx.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"

const int DebugQueue_MaxVertices = 1024;
const int DebugQueue_MaxIndices = 2048;

const int DebugQueue_VerticesPerCube = 8;
const int DebugQueue_IndicesPerCube = 4 * 2 * 3;

const int DebugQueue_MaxSpheres = 1024;

// point order defined by ShadowUtil::CalculatePoints()
// TODO: probably we could have AddCube() pass in this points array instead and have something more generic
const int DebugQueue_CubeIndices[DebugQueue_IndicesPerCube] =
{
	// near
	0, 1,
	1, 3,
	3, 2,
	2, 0,

	// far
	4, 5,
	5, 7,
	7, 6,
	6, 4, 

	// connecting
	0, 4,
	1, 5,
	2, 6, 
	3, 7,
};

DebugQueue::DebugQueue()
	: m_vertices(new glm::vec3[DebugQueue_MaxVertices])
	, m_indices(new int[DebugQueue_MaxIndices])
	, m_spheres(new glm::vec4[DebugQueue_MaxSpheres])
	, m_capturing(true)
{
	Reset();
}

DebugQueue::~DebugQueue()
{
	delete[] m_vertices;
	delete[] m_indices;
}

void DebugQueue::Reset()
{
	if (m_capturing)
	{
		m_numVertices = 0;
		m_numIndices = 0;

		m_numSpheres = 0;
	}
}

void DebugQueue::AddLine(const glm::vec3& point1, const glm::vec3& point2)
{
	if (!m_capturing)
		return;

	if (m_numVertices + 2 <= DebugQueue_MaxVertices &&
		m_numIndices + 2 <= DebugQueue_MaxIndices)
	{
		int numVertices = m_numVertices;
		m_vertices[numVertices + 0] = point1;
		m_vertices[numVertices + 1] = point2;
		m_numVertices += 2;

		m_indices[m_numIndices++] = numVertices + 0;
		m_indices[m_numIndices++] = numVertices + 1;
	}
}

void DebugQueue::AddCube(const glm::vec3* points8)
{
	if (!m_capturing)
		return;

	if (m_numVertices + DebugQueue_VerticesPerCube <= DebugQueue_MaxVertices &&
		m_numIndices  + DebugQueue_IndicesPerCube <= DebugQueue_MaxIndices)
	{
		memcpy(m_vertices + m_numVertices, points8, sizeof(glm::vec3) * DebugQueue_VerticesPerCube);

		int* iPtr = m_indices + m_numIndices;
		for (int i = 0; i < DebugQueue_IndicesPerCube; ++i)
			*iPtr++ = DebugQueue_CubeIndices[i] + m_numVertices;

		m_numVertices += DebugQueue_VerticesPerCube;
		m_numIndices += DebugQueue_IndicesPerCube;
	}
}

void DebugQueue::AddSphere(const glm::vec3& pos, const float radius)
{
	if (!m_capturing)
		return;

	if (m_numSpheres < DebugQueue_MaxSpheres)
		m_spheres[m_numSpheres++] = glm::vec4(pos, radius);
}
