#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Tweak/TweakClass.h"

class Device;
class Scene;
class UnitSphere;
class UnitCube;
class ConfigFile;

class World : public SceneObject, public TweakClass
{
public:
	friend class SceneObject;
	struct Setup : public SceneObject::Setup
	{
		Device* device;
		const ConfigFile* config;
	};

	~World();

	void Update(Scene* scene, float dt) override {}
	void PreRender(Device* device, Camera* camera);
	void Render(Device* device, const ObjectRenderData& renderData, const SceneRenderPass sceneRenderPass) const override;

private:
	World(const Setup& setup);

	struct CBuffer
	{
		glm::matrix m_viewMatrix;

		glm::vec3	m_eyePos;
		float		m_padding;

		float		m_uvScale;
		float		m_sampleZ;
		float		m_padding2, m_padding3;
	} m_cbuffer;

	UnitSphere* m_sphere;
	UnitCube* m_cube;
};
