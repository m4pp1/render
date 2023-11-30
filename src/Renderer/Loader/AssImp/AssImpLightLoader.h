#pragma once

class SceneObject;
struct Light;

const struct aiLight* FindLightInScene(const struct aiScene* srcScene, const struct aiString& name);
void SetupLight(const struct aiNode* srcNode, const struct aiLight* srcLight, Light& dstLight);

// TODO: remove me
//void AssImpLoadLights(const struct aiScene* srcScene, SceneObject* attachObject);
