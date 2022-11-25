#pragma once
#include "stdafx.h"

class DebugQueue
{
public:
	friend class DebugPass;

	DebugQueue();
	~DebugQueue();

	void Reset();
	void SetCapturing(bool capturing) { m_capturing = capturing; }

	void AddLine(const glm::vec3& point1, const glm::vec3& point2);
	void AddCube(const glm::vec3* points8);

	void AddSphere(const glm::vec3& pos, const float radius);

protected:
	bool m_capturing;

	glm::vec3* m_vertices;
	int* m_indices;
	int m_numVertices;
	int m_numIndices;

	glm::vec4* m_spheres;
	int m_numSpheres;
};
