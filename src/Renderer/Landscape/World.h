#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"

class Device;
class Scene;
class UnitSphere;
class UnitCube;

class World : public SceneObject
{
public:
	World(Device* device);
	~World();

	void Update(Scene* scene, float dt) override {}
	void Render(Device* device, const ObjectRenderData& renderData, const SceneRenderPass sceneRenderPass) const override;

private:
	UnitSphere* m_sphere;
	UnitCube* m_cube;
};
