#pragma once
#include "stdafx.h"

// - was intended for queueing debugs for another view render 
//   (eg. rendering volumes from the shadow caster view in the main view).
// - i deliberately originally implemented debug rendering outside RenderAPI
//   but there are possibly cases where it migh be useful
// - i think it's largely redundant now, but it's interesting so i'm leaving it
class DebugQueue
{
public:
	friend class DebugGraphNode;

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
